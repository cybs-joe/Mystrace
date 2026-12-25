#include <cctype>
#include <csignal>
#include <map>
#include <cstdlib>
#include <fcntl.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/user.h>
#include <unistd.h>
#include <iostream>
#include <unordered_map>
#include "syscall_names.h"
#include "errno_names.h"
using namespace std;

string sys(long syscall_num){
    auto it = SYSCALL_NAMES.find(syscall_num);
    if(it == SYSCALL_NAMES.end()){
        return to_string(syscall_num);
    }
    else{
        return it -> second;
    }
}

string err(long num){
    auto it = ERRNO_NAMES.find(num);
    if(it == ERRNO_NAMES.end()){
        return to_string(num);
    }
    else {
        return it -> second;
    }
}

string read_string(pid_t pid , unsigned long address){
    string result;
    char bytes[8];
    while (result.size() < 4096 ) {
        long word = ptrace(PTRACE_PEEKDATA , pid , address , nullptr);
        memcpy(bytes,&word,8);
        for(int i = 0 ; i < 8 ; i++ ){
            if (bytes[i] == '\0'){
                return result;
            }
            else{
                result += bytes[i];
            }
        }
        address += 8;
    }
    return  result;
}

string read_buffer(pid_t pid, unsigned long addr, size_t len) {
    string result;
    size_t limit = min(len, (size_t)32);       // like strace: show max 32 bytes
    while (result.size() < limit) {
        long word = ptrace(PTRACE_PEEKDATA, pid, addr, nullptr);
        char bytes[8];
        memcpy(bytes, &word, 8);
        for (int i = 0; i < 8 && result.size() < limit; i++) {
            if(bytes[i] == '\n'){
                result += "\\n";
            }
            else if(bytes[i]== '\t'){
                result += "\\t";
            }
            else if (bytes[i]=='"') {
                result += "\\\"";
            }
            else if (!isprint(bytes[i])) {
                result += '.';
            }
            else{
                result += bytes[i];
            }
        }
        addr += 8;
    }
    if(len > limit){
        result += "........";
    }
    return result;
}


string open_flags(unsigned long flags){
    string result;
    int mode = flags & O_ACCMODE;
    if(mode == O_RDONLY){
        result = "O_RDONLY";
    }
    else if(mode == O_WRONLY){
        result = "O_WRONLY";
    }
    else if (mode == O_RDWR) {
        result = "O_RDWR";
    }

    if(flags & O_CLOEXEC){
        result += "|O_CLOEXEC";
    }
    if(flags & O_CREAT){
        result += "|O_CREAT";

    } 
    if(flags & O_EXCL){
        result += "|O_EXCL";

    } 
    if(flags & O_TRUNC){
        result += "|O_TRUNC";

    } 
    if(flags & O_APPEND){
        result += "|O_APPEND";
        
    } 
    if(flags & O_NONBLOCK){
        result += "|O_NONBLOCK";
    }
    if(flags & O_DIRECTORY){
        result += "|O_DIRECTORY";
    }

    return result;

}
struct ArgsInfo{

    int nargs;
    string types;
};
static const unordered_map<string , ArgsInfo> ARG_TYPES = {
    {"openat",      {3, "fso"}},
    {"access",      {2, "sx"}},
    {"newfstatat",  {4, "fsxx"}},
    {"close",       {1, "d"}},
    {"read" ,       {3, "dxd"}},
    {"write",       {3, "dbd"}},
    {"fstat",       {2, "dx"}},
    {"brk",         {1, "x"}},
    {"execve",      {3, "sxx"}},
    {"mmap",        {6, "xxxxxx"}}
    
};

int main(int argc , char* argv[]){
    if (argc < 2){
            cerr << "mystrace <program> [args..]" << endl;
            return 1;
    }
     pid_t pid = fork();
            if (pid == -1){
                perror("fork");
                return 1;
            }
            else if (pid == 0) {
                ptrace(PTRACE_TRACEME , 0 , nullptr , nullptr);
                execvp(argv[1] , argv+1);
                perror("execvp");
                _exit(1);
            }
            else {
                int status;
                waitpid(pid, &status ,  0);
                if (!WIFSTOPPED(status)) {
                    if (WIFEXITED(status)) {
                        cout << "exited with " << WEXITSTATUS(status) << endl;
                        return 0;
                    }
                }
                
                long ptrace_options = PTRACE_O_TRACESYSGOOD | PTRACE_O_TRACEFORK | PTRACE_O_TRACEVFORK | PTRACE_O_TRACECLONE | PTRACE_O_TRACEEXEC;
                ptrace(PTRACE_SETOPTIONS , pid , nullptr , (void*) ptrace_options);
                map<pid_t, bool> in_syscall;          
                in_syscall[pid] = false;
                ptrace(PTRACE_SYSCALL, pid, nullptr, nullptr);
                while (!in_syscall.empty()) {
                    int sig = 0;
                    pid_t p = waitpid(-1, &status, __WALL);

                    if (p ==-1) {
                        break;
                    }

                    if (WIFEXITED(status) || WIFSIGNALED(status)) {
                        if (in_syscall[p]) {
                            cout << " = ?" << endl;
                        }
                        cout << dec << "[pid " << p << "] ";
                        if (WIFEXITED(status)) {
                            cout << "exited with " << WEXITSTATUS(status) << endl;
                        } else {
                            cout << "killed by signal " << WTERMSIG(status) << endl;
                        }
                        in_syscall.erase(p);
                        continue;
                    }

                    if (in_syscall.find(p) == in_syscall.end()) {
                        in_syscall[p] = false;
                        if (WSTOPSIG(status) == SIGSTOP) {
                            ptrace(PTRACE_SYSCALL, p, nullptr, nullptr);
                            continue;
                        }
                    }

                    int s = WSTOPSIG(status);
                    if (s == SIGTRAP && (status >> 16) != 0) {
                        
                    }
                    else if (s != (SIGTRAP | 0x80)) {
                        sig = s;      
                        cout << "--- " << strsignal(sig) << " ---" << endl;
                    }
                    else{
                    struct user_regs_struct regs;
                    ptrace(PTRACE_GETREGS , p , nullptr , &regs);

                    if(!in_syscall[p]){
                        cout << sys(regs.orig_rax) << "(";

                        unsigned long args[6] = {regs.rdi, regs.rsi, regs.rdx, regs.r10, regs.r8, regs.r9};

                        int n=6;
                        string types = "xxxxxx";
                        auto it = ARG_TYPES.find(sys(regs.orig_rax));
                        if(it != ARG_TYPES.end()){
                           n = it->second.nargs;
                           types = it->second.types;
                        }
                        for(int i = 0 ; i<n;i++){
                            if(i>0){
                                cout << ", ";
                            }
                            if(types[i]=='s'){
                                cout <<"\"" <<  read_string( p,  args[i]) << "\"";
                            }
                            else if (types[i] == 'b') {
                                cout << "\"" << read_buffer( p, args[i], args[i+1]) << "\"";
                            }
                            else if (types[i] == 'd') {
                                cout << dec << (long)args[i];                        
                            }
                            else if (types[i] == 'f') {
                                int fd = (int)args[i];
                                if (fd == AT_FDCWD) {
                                    cout << "AT_FDCWD";
                                }
                                else {
                                 cout << dec << (long)args[i];
                                }
                            }
                            else if (types[i] == 'o') {
                                cout << open_flags(args[i]);
                            }
                            else{
                                cout << "0x" << hex << args[i];
                            }
                        }
                        cout << ")";

                }
                    else {
                        long ret = long(regs.rax);
                        cout << " = " << dec ;
                        if(ret >= -4095 && ret<=-1){
                            cout << "-1 " << err(-ret) << " (" << strerror(-ret) << ")";
                        }
                        else {
                            cout << ret;
                        }
                        cout << endl;
                    }
                    in_syscall[p] = !in_syscall[p];
                }
                ptrace(PTRACE_SYSCALL, p, nullptr, (void*)(long)sig);
                }
    }
}