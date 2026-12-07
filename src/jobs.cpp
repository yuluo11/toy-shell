#include "toysh/jobs.hpp"

#include <cerrno>
#include <cstdio>
#include <sys/wait.h>

namespace toysh{

    volatile sig_atomic_t g_child_signal=0;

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
                std::perror("waitpid\n");
                break;
            }
        }

        g_child_signal=0; 
    }
}