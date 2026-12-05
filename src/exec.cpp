#include "toysh/exec.hpp"
#include "toysh/sig_handler.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <vector>

#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace toysh {

    void exec_single_cmd(
        std::vector<Command>& cmds,
        bool is_background,
        int& lstatus
    ){
        //构造argv
        std::vector< char*> argv;

        for(std::string &arg:cmds[0].cmd_args)
            argv.push_back(arg.data());

        argv.push_back(nullptr);
        
        pid_t pid=fork();
        
        switch(pid){
            case -1:{
            // fork 失败
            std::perror("toysh: fork");
            lstatus=1;
            return;
        }

            case 0:{
                // 子进程分支
                struct sigaction da={0};
                da.sa_handler=SIG_DFL;
                da.sa_flags=0;

                if(sigemptyset(&da.sa_mask)==-1) {
                    std::perror("sigemptyset");
                    _exit(126);
                }

                if(sigaction(SIGINT,&da,nullptr)==-1) {
                    std::perror("sigaction(SIGINT)");
                    _exit(126);
                }

                if(sigaction(SIGQUIT,&da,nullptr)==-1) {
                    std::perror("sigaction(SIGQUIT)");
                    _exit(126);
                }

                //输入重定向
                if(cmds[0].infile.has_value()){
                    int in_fd=open(cmds[0].infile->c_str(),O_RDONLY);

                    if(in_fd==-1){
                        std::perror(cmds[0].infile->c_str());
                        _exit(1);
                    }

                    if(in_fd!=STDIN_FILENO){
                        if(dup2(in_fd,STDIN_FILENO)==-1){
                            std::perror("dup2");
                            close(in_fd);
                            _exit(1);
                        }
                        close(in_fd);
                    }
                }

                //输出重定向
                if(cmds[0].outfile.has_value()){
                    int flags=O_WRONLY|O_CREAT|(cmds[0].is_append?O_APPEND:O_TRUNC);
                    int out_fd=open(cmds[0].outfile->c_str(),flags,0666);

                    if(out_fd==-1){
                        std::perror(cmds[0].outfile->c_str());
                        _exit(1);
                    }

                    if(out_fd!=STDOUT_FILENO){
                        if(dup2(out_fd,STDOUT_FILENO)==-1){
                            std::perror("dup2");
                            close(out_fd);
                            _exit(1);

                        }
                        close(out_fd);
                    }
                }
                
                if(execvp(argv[0], argv.data()) == -1) {
                    int exec_error = errno;

                    std::fprintf(
                        stderr,
                        "toysh: %s: %s\n",
                        cmds[0].cmd_args[0].c_str(),
                        std::strerror(exec_error)
                    );

                    if(exec_error == ENOENT) {
                        _exit(127);
                    }

                    _exit(126);
                }

                // execvp 成功时不会返回。
                _exit(127);
            }

            default:{
                // 父进程分支。
                // fork() 在父进程中返回子进程的 PID，必定大于 0。

                if(is_background){
                    lstatus=0;
                    break;
                }

                int cstatus=0;
                bool succ=false;

                while(true){
                    pid_t result=waitpid(pid,&cstatus,0);

                    if(result==pid) {
                        succ=true;
                        break;
                    }

                    if(result==-1&&errno ==EINTR) {
                        continue;
                    }

                    if(result==-1) {
                        std::perror("waitpid");
                        lstatus=1;
                        break;
                    }
                }

                if (succ){
                    if(WIFEXITED(cstatus)){
                        lstatus=WEXITSTATUS(cstatus);
                    } else if(WIFSIGNALED(cstatus)){
                        lstatus=128+WTERMSIG(cstatus);
                    } else{
                        lstatus=1;
                    }
                }

                toysh::g_terminal_signal = 0;
                break;
            }
        }
    }

} 