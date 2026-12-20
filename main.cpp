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

struct ArgsInfo{

    int nargs;
    string types;
};
static const unordered_map<string , ArgsInfo> ARG_TYPES = {
    {"openat",      {3, "xsx"}},
    {"access",      {2, "sx"}},
    {"newfstatat",  {4, "xsxx"}},
    {"close",       {1, "x"}},
    {"read" ,       {3, "xxx"}},
    {"write",       {3, "xxx"}},
    {"fstat",       {2, "xx"}},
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
                bool in_syscall = false;
                while (true) {
                    ptrace(PTRACE_SYSCALL , pid , nullptr , nullptr);
                    waitpid(pid, &status, 0);
                
                    if (WIFEXITED(status)) {
                        if(in_syscall == true){
                            cout << " = ?" << endl; 
                        }
                        cout << "exited with " << WEXITSTATUS(status) << endl;
                        break;
                    }
                    else if (WIFSIGNALED(status)) {
                        cout << "killed by signal " << WTERMSIG(status) << endl;
                        break;
                    }
                    struct user_regs_struct regs;
                    ptrace(PTRACE_GETREGS , pid , nullptr , &regs);

                    if(!in_syscall){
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
                                cout <<"\"" <<  read_string( pid,  args[i]) << "\"";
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
                    in_syscall = !in_syscall;
                }
    }
}