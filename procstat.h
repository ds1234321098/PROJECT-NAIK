#pragma once
#include <string>
#include <sys/types.h>

struct process_info {
    pid_t pid = 0;
    std::string comm;
    char state = 0;
    pid_t ppid = 0;
    unsigned long utime = 0;
    unsigned long stime = 0;
    int num_threads = 0;
    long rss = 0;
};

bool read_procstat(pid_t pid, process_info& out);
std::string get_state_desc(char state);

