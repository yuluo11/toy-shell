#include "toysh/sig_handler.hpp"

#include <cerrno>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>



//这里要考虑可重入问题不能用cont，cerr等

namespace toysh{
    //处理SIGINT和SIGQUIT

    volatile sig_atomic_t g_terminal_signal=0;
    volatile sig_atomic_t g_child_signal=0;
    
    void sigsegvHandler(int signal_number) {
        g_terminal_signal = signal_number;

        const char newline = '\n';
        (void)write(STDOUT_FILENO, &newline, 1);
    }

    //处理SIGCHLD
    void sigchldHandler(int){
            g_child_signal=1;
    }

    void reap_background_chlid(){
        while(1){
            int chld_status=0;
            
            pid_t res=waitpid(-1,&chld_status,WNOHANG);

                //成功回收一个子进程
            if(res>0)
                continue;

            //没有可回收子进程
            if(res==0)
                break;

            //waitpid被打断
            if(res==-1&&errno==EINTR)
                continue;
                
            //没有子进程
            if(res==-1&&errno==ECHILD)
                break;
                
            if(res==-1){
                std::perror("waitpid");
                break;
            }
        }

        g_child_signal=0;   
    }
}