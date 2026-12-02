#pragma once

struct mem_info {
    long long mem_total = 0;
    long long mem_available = 0;
};

bool read_meminfo(mem_info& out);

