#include "memread.h"
#include "procstat.h"
#include <iostream>
#include <iomanip>
#include <cstdint>
#include <cstdlib>
#include <cerrno>
#include <cstring>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/timerfd.h>

using namespace std;

int main(int argc, char** argv) {
    // If no PID is passed, monitor this program itself
    pid_t target_pid = (argc > 1) ? static_cast<pid_t>(atoi(argv[1])) : getpid();

    long ticks = sysconf(_SC_CLK_TCK);
    if (ticks <= 0) {
        cerr << "error: could not get clock ticks per second\n";
        return 1;
    }

    // 1. Create the timerfd (fires every 2 seconds)
    int tfd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC);
    if (tfd == -1) {
        perror("timerfd_create");
        return 1;
    }

    struct itimerspec ts = {};
    ts.it_value.tv_sec = 2;     // First tick after 2s
    ts.it_interval.tv_sec = 2;  // Repeat every 2s
    if (timerfd_settime(tfd, 0, &ts, nullptr) == -1) {
        perror("timerfd_settime");
        close(tfd);
        return 1;
    }

    // 2. Create the epoll instance
    int epfd = epoll_create1(EPOLL_CLOEXEC);
    if (epfd == -1) {
        perror("epoll_create1");
        close(tfd);
        return 1;
    }

    // 3. Register timerfd with epoll
    struct epoll_event ev = {};
    ev.events = EPOLLIN;
    ev.data.fd = tfd;
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, tfd, &ev) == -1) {
        perror("epoll_ctl");
        close(tfd);
        close(epfd);
        return 1;
    }

    cout << "Monitoring PID " << target_pid << " every 2 seconds (Ctrl+C to stop)...\n";

    // 4. The Event Loop
    struct epoll_event events[4];
    while (true) {
        int nfds = epoll_wait(epfd, events, 4, -1);
        if (nfds == -1) {
            if (errno == EINTR) continue;
            perror("epoll_wait");
            break;
        }

        for (int i = 0; i < nfds; i++) {
            if (events[i].data.fd == tfd) {
                // MUST read 8 bytes from timerfd to reset the alarm
                uint64_t expirations = 0;
                if (read(tfd, &expirations, sizeof(expirations)) != sizeof(expirations)) {
                    perror("read(timerfd)");
                    continue;
                }

                // Call Step 1 (memread)
                mem_info mem;
                if (read_meminfo(mem)) {
                    cout << "\n[Mem] Total: " << mem.mem_total
                         << " kB | Available: " << mem.mem_available << " kB\n";
                } else {
                    cerr << "[Mem] error: " << strerror(errno) << "\n";
                }

                // Call Step 2 (procstat) - all 8 fields
                process_info pinfo;
                if (read_procstat(target_pid, pinfo)) {
                    cout << fixed << setprecision(2);
                    cout << "[PID " << pinfo.pid << " (" << pinfo.comm << ")]\n"
                         << "  State:   " << pinfo.state << " (" << get_state_desc(pinfo.state) << ")\n"
                         << "  PPID:    " << pinfo.ppid << "\n"
                         << "  utime:   " << static_cast<double>(pinfo.utime) / ticks << " s\n"
                         << "  stime:   " << static_cast<double>(pinfo.stime) / ticks << " s\n"
                         << "  Threads: " << pinfo.num_threads << "\n"
                         << "  RSS:     " << pinfo.rss << " pages\n";
                } else {
                    cerr << "[PID " << target_pid << "] error: " << strerror(errno) << "\n";
                }
            }
        }
    }

    close(tfd);
    close(epfd);
    return 0;
}

