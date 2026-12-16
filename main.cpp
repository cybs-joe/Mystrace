#include <cstdio>
#include <string>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/user.h>
#include <unistd.h>
#include <iostream>
#include "syscall.h"
#include "syscall_names.h"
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
                        cout << sys(regs.orig_rax);
                    }
                    else {
                        cout << " = " << long(regs.rax) << endl;
                    }
                    in_syscall = !in_syscall;
                }
    }
}