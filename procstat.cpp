#include "procstat.h"
#include <sstream>
#include <unordered_map>
#include <cerrno>
#include <cctype>
#include <climits>
#include <cstdlib>
#include <unistd.h>
#include <fcntl.h>

using namespace std;

static const unordered_map<char, string> p_state = {
    {'R', "Running"}, {'S', "Sleeping"}, {'D', "Disk sleep"},
    {'Z', "Zombie"},  {'T', "Stopped"},  {'t', "Tracing"},
    {'X', "Dead"},    {'K', "Wakekill"}, {'W', "Waking"},
    {'P', "Parked"},  {'I', "Idle"}
};

string get_state_desc(char state) {
    auto it = p_state.find(state);
    return (it != p_state.end()) ? it->second : "Unknown";
}

static bool to_long(const string& s, long& out) {
    if (s.empty() || !isdigit(static_cast<unsigned char>(s[0]))) return false;
    char* end;
    errno = 0;
    long v = strtol(s.c_str(), &end, 10);
    if (errno != 0 || *end != '\0') return false;
    out = v;
    return true;
}

static bool read_file_stat(int fd, string& str, size_t max_size) {
    char buf[256];
    while (ssize_t numbytes = read(fd, buf, sizeof(buf))) {
        if (numbytes == -1) {
            if (errno == EINTR) continue;
            return false;
        }
        if (str.size() + static_cast<size_t>(numbytes) > max_size) {
            errno = EFBIG;
            return false;
        }
        str.append(buf, numbytes);
    }
    return true;
}

static bool parse_stat(const string& str, process_info& out) {
    size_t lparen = str.find('(');
    size_t rparen = str.rfind(')');
    if (lparen == string::npos || rparen == string::npos || rparen <= lparen)
        return false;
    if (lparen < 2 || str[lparen - 1] != ' ')
        return false;

    long p;
    if (!to_long(str.substr(0, lparen - 1), p) || p <= 0 || p > INT_MAX)
        return false;

    out.pid = static_cast<pid_t>(p);
    out.comm = str.substr(lparen + 1, rparen - lparen - 1);

    istringstream iss(str.substr(rparen + 1));
    string skip;
    iss >> out.state >> out.ppid;
    for (int i = 0; i < 9; i++) iss >> skip;
    iss >> out.utime >> out.stime;
    for (int i = 0; i < 4; i++) iss >> skip;
    iss >> out.num_threads;
    for (int i = 0; i < 3; i++) iss >> skip;
    iss >> out.rss;
    return !iss.fail();
}

bool read_procstat(pid_t pid, process_info& out) {
    string path = "/proc/" + to_string(pid) + "/stat";
    int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd == -1) return false;

    string str;
    if (!read_file_stat(fd, str, 4096)) {
        int saved = errno;
        close(fd);
        errno = saved;
        return false;
    }
    close(fd);
    return parse_stat(str, out);
}

