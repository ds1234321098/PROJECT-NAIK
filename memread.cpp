#include "memread.h"
#include <string>
#include <sstream>
#include <cerrno>
#include <unistd.h>
#include <fcntl.h>

using namespace std;

static const size_t MAX_MEM_SIZE = 8192;

static bool read_file_mem(const char* path, string& out) {
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd == -1) return false;

    char buf[1024];
    while (ssize_t read_bytes = read(fd, buf, sizeof(buf))) {
        if (read_bytes == -1) {
            if (errno == EINTR) continue;
            int saved = errno;
            close(fd);
            errno = saved;
            return false;
        }
        if (out.size() + static_cast<size_t>(read_bytes) > MAX_MEM_SIZE) {
            close(fd);
            errno = EFBIG;
            return false;
        }
        out.append(buf, read_bytes);
    }
    close(fd);
    return true;
}

static bool get_kb(const string& str, const string& key, long long& out) {
    istringstream iss(str);
    string line;
    while (getline(iss, line)) {
        istringstream ls(line);
        string k;
        long long val;
        if (ls >> k >> val && k == key) {
            out = val;
            return true;
        }
    }
    return false;
}

bool read_meminfo(mem_info& out) {
    string str;
    if (!read_file_mem("/proc/meminfo", str)) return false;
    return get_kb(str, "MemTotal:", out.mem_total) &&
           get_kb(str, "MemAvailable:", out.mem_available);
}
