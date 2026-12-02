#include<iostream>
#include<iomanip>
#include<string>
#include<sstream>
#include<unordered_map>
#include<cerrno>
#include<cctype>
#include<climits>
#include<cstdlib>
#include<cstring>
#include<unistd.h>
#include<fcntl.h>
using namespace std;
struct process_info
{
    pid_t pid=0;
    string comm; // file name of executable
    char state=0; // current state of process
    pid_t ppid=0; // parent pid
    unsigned long utime=0; // total time in user mode (clock ticks)
    unsigned long stime=0; // total time in kernel mode (clock ticks)
    int num_threads=0; // number of threads used by this process
    long rss=0; // number of pages used by this process
};
unordered_map<char,string> p_state={
    {'R',"Running"},
    {'S',"Sleeping in an interruptible wait"},
    {'D',"Waiting in uninterruptible disk sleep"},
    {'Z',"Zombie"},
    {'T',"Stopped"},
    {'t',"Tracing"},
    {'X',"Dead"},
    {'K',"Wakekill"},
    {'W',"Waking"},
    {'P',"Parked"},
    {'I',"Idle"}
};
bool to_long(const string& s,long& out) // fix: replaces stoi, which throws and accepts "12abc"
{
    if (s.empty() || !isdigit(static_cast<unsigned char>(s[0]))) return false;
    char* end;
    errno=0;
    long v=strtol(s.c_str(),&end,10);
    if (errno!=0 || *end!='\0') return false;
    out=v;
    return true;
}
bool read_file(int fd,string& str,size_t max_size) // fix: size cap is now a parameter
{
    const int bufsize=256;
    char buf[bufsize];
    while(ssize_t numbytes=read(fd,buf,bufsize))
    {
        if (numbytes==-1)
        {
            if (errno==EINTR)
                continue; // fix: signal interrupted read(), retry
            return false;
        }
        if (str.size()+static_cast<size_t>(numbytes)>max_size) // fix: fail instead of growing forever
        {
            errno=EFBIG;
            return false;
        }
        str.append(buf,numbytes);
    }
    return true;
}
bool parse_stat(const string& str,process_info& out)
{
    size_t lparen=str.find('(');
    size_t rparen=str.rfind(')');
    if (lparen==string::npos || rparen==string::npos || rparen<=lparen)
        return false;
    if (lparen<2 || str[lparen-1]!=' ')
        return false; // fix: pid field must be "<digits> " before '('
    long p;
    if (!to_long(str.substr(0,lparen-1),p) || p<=0 || p>INT_MAX)
        return false; // fix: no throwing
    out.pid=static_cast<pid_t>(p);
    out.comm=str.substr(lparen+1,rparen-lparen-1);
    istringstream iss(str.substr(rparen+1));
    string skip;
    iss>>out.state>>out.ppid;
    for (int i=0;i<9;i++) iss>>skip; // skip fields 5 to 13
    iss>>out.utime>>out.stime;
    for (int i=0;i<4;i++) iss>>skip; // skip fields 16 to 19
    iss>>out.num_threads;
    for (int i=0;i<3;i++) iss>>skip; // skip fields 21 to 23
    iss>>out.rss;
    return !iss.fail();
}
int main(int argc,char** argv)
{
    if (argc!=2)
    {
        string error="usage: procstat <pid>\n";
        write(2,error.c_str(),error.size());
        return 1;
    }
    long p;
    if (!to_long(argv[1],p) || p<=0 || p>INT_MAX) // fix: validate pid before building a path
    {
        string error="procstat: invalid pid (must be a positive integer)\n";
        write(2,error.c_str(),error.size());
        return 1;
    }
    string path="/proc/"+to_string(p)+"/stat"; // fix: path built from the validated number, not raw argv
    int fd=open(path.c_str(),O_RDONLY | O_CLOEXEC);
    if (fd==-1)
    {
        string error;
        if (errno==ENOENT) // fix: missing pid is a normal case
            error="procstat: pid "+to_string(p)+": no such process (it may have exited)\n";
        else
            error="procstat: "+path+": "+strerror(errno)+"\n"; // fix: error includes the reason
        write(2,error.c_str(),error.size());
        return 1;
    }
    process_info result;
    string str;
    if (!read_file(fd,str,4096)) // fix: cap of 4096 for this file
    {
        int saved=errno; // fix: close() can overwrite errno, so save it first
        close(fd);
        string error="procstat: "+path+": "+strerror(saved)+"\n";
        write(2,error.c_str(),error.size());
        return 1;
    }
    close(fd);
    if (!parse_stat(str,result))
    {
        string error="procstat: "+path+": could not parse\n";
        write(2,error.c_str(),error.size());
        return 1;
    }
    long ticks=sysconf(_SC_CLK_TCK); // ticks per second, used to convert utime and stime
    if (ticks<=0)
    {
        string error="procstat: could not get clock ticks per second\n";
        write(2,error.c_str(),error.size());
        return 1;
    }
    string state_desc="Unknown";
    if (p_state.count(result.state))
        state_desc=p_state[result.state];
    cout<<fixed<<setprecision(2);
    cout<<"PID: "<<result.pid<<"\n";
    cout<<"Comm: "<<result.comm<<"\n";
    cout<<"State: "<<result.state<<" ("<<state_desc<<")\n";
    cout<<"PPID: "<<result.ppid<<"\n";
    cout<<"utime: "<<static_cast<double>(result.utime)/ticks<<" s\n"; // ticks -> seconds
    cout<<"stime: "<<static_cast<double>(result.stime)/ticks<<" s\n";
    cout<<"Threads: "<<result.num_threads<<"\n";
    cout<<"RSS (pages): "<<result.rss<<"\n";
    return 0;
}
