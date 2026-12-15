#include <cstdio>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/user.h>
#include <unistd.h>
#include <iostream>
using namespace std;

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
                while (true) {
                    ptrace(PTRACE_SYSCALL , pid , nullptr , nullptr);
                    waitpid(pid, &status, 0);
                
                    if (WIFEXITED(status)) {
                        cout << "exited with " << WEXITSTATUS(status) << endl;
                        break;
                    }
                    else if (WIFSIGNALED(status)) {
                        cout << "killed by signal " << WTERMSIG(status) << endl;
                        break;
                    }
                    struct user_regs_struct regs;
                    ptrace(PTRACE_GETREGS , pid , nullptr , &regs);
                    cout << regs.orig_rax << endl;
                }
    }
}