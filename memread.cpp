#include<iostream>
#include<string>
#include<sstream>
#include<cstring>
#include<cerrno>
#include<unistd.h>
#include<fcntl.h>
using namespace std;
const size_t max_size=8192;
bool read_file(const char* path, string& out)
{
    int fd1=open(path,O_RDONLY|O_CLOEXEC);
    if (fd1==-1)
        return false;
    const int buf_size=1024;
    char buf[buf_size];
    while(ssize_t read_bytes=read(fd1,buf,buf_size))
    {
        if (read_bytes==-1)
        {
            if (errno==EINTR)
                continue;
            int saved=errno;
            close(fd1);
            errno=saved;
            return false;
        }
        if (out.size()+read_bytes>max_size)
        {
            close(fd1);
            errno=EFBIG;
            return false;
        }
        out.append(buf,read_bytes);
    }
    close(fd1);
    return true;
}
bool get_kb(const string& str, const string& key, long long& out)
{
    istringstream iss(str);
    string line;
    while(getline(iss,line))
    {
        istringstream ls(line);
        string k;
        long long val;
        if (ls>>k>>val && k==key)
        {
            out=val;
            return true;
        }
    }
    return false;
}
int main(int argc, char** argv)
{
    const char* path=(argc>1)?argv[1]:"/proc/meminfo";
    string str;
    if (!read_file(path,str))
    {
        string error="memread: "+string(path)+": "+strerror(errno)+"\n";
        write(2,error.c_str(),error.size());
        return 1;
    }
    long long mem_total, mem_available;
    if (!get_kb(str,"MemTotal:",mem_total) || !get_kb(str,"MemAvailable:",mem_available))
    {
        string error="memread: "+string(path)+": could not parse MemTotal/MemAvailable\n";
        write(2,error.c_str(),error.size());
        return 1;
    }
    cout<<"MemTotal: "<<mem_total<<" kB\n";
    cout<<"MemAvailable: "<<mem_available<<" kB\n";
    return 0;
}
