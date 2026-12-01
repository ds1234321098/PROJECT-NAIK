#include<iostream>
#include<string>
#include<sstream>
#include<unistd.h>
#include<fcntl.h>
using namespace std;
int main()
{
    const char* path="/proc/meminfo";
    int fd1=open(path,O_RDONLY);
    if (fd1==-1)
    {
        string error="CANT OPEN MEMINFO\n";
        write(2,error.c_str(),error.size());
        return 1;
    }
    const int buf_size=1024;
    char buf[buf_size];
    string str;
    while(ssize_t read_bytes=read(fd1,buf,buf_size))
    {
        if (read_bytes==-1)
        {
            string error="ERROR IN READING MEMINFO\n";
            write(2,error.c_str(),error.size());
            close(fd1);
            return 1;
        }
        str.append(buf,read_bytes);
    }
    close(fd1);
    istringstream iss(str);
    string line;
    long long mem_total=0, mem_available=0;
    while(getline(iss,line))
    {
        istringstream ls(line);
        string key;
        long long val;
        if (ls>>key>>val)
        {
            if (key=="MemTotal:") mem_total=val;
            else if (key=="MemAvailable:") mem_available=val;
        }
    }
    cout<<"MemTotal: "<<mem_total<<" kB\n";
    cout<<"MemAvailable: "<<mem_available<<" kB\n";
    return 0;
}
