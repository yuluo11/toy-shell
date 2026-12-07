#include "toysh/exec.hpp"
#include "toysh/sig_handler.hpp"

#include <array>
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
            std::perror("fork\n");
            lstatus=1;
            return;
        }

            case 0:{
                // 子进程分支
                struct sigaction da={0};
                da.sa_handler=SIG_DFL;
                da.sa_flags=0;

                if(sigemptyset(&da.sa_mask)==-1) {
                    std::perror("sigemptyset\n");
                    _exit(126);
                }

                if(sigaction(SIGINT,&da,nullptr)==-1) {
                    std::perror("sigaction(SIGINT)\n");
                    _exit(126);
                }

                if(sigaction(SIGQUIT,&da,nullptr)==-1) {
                    std::perror("sigaction(SIGQUIT)\n");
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
                            std::perror("dup2\n");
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
                            std::perror("dup2\n");
                            close(out_fd);
                            _exit(1);

                        }
                        close(out_fd);
                    }
                }
                
                if(execvp(argv[0], argv.data()) == -1){
                    int exec_error = errno;

                    std::fprintf(
                        stderr,
                        "toysh: %s: %s\n",
                        cmds[0].cmd_args[0].c_str(),
                        std::strerror(exec_error)
                    );

                    if(exec_error == ENOENT){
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

                    if(result==-1&&errno ==EINTR){
                        continue;
                    }

                    if(result==-1){
                        std::perror("waitpid\n");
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
    void exec_pipeline(
        std::vector<Command>& cmds,
        bool is_background,
        int& lstatus
    ){
        if(cmds.size()>1){
            const std::size_t n=cmds.size();
            std::vector<std::array<int, 2>> pipes(n - 1);
            bool pipe_ok=true;

            //创建n-1个管道
            for(std::size_t i=0;i<n-1;i++){
                if(pipe(pipes[i].data())==-1){
                    std::perror("pipe\n");
                    
                    for(std::size_t j=0;j<i;j++){
                        close(pipes[j][0]);
                        close(pipes[j][1]);
                    }
                    lstatus=1;
                    pipe_ok=false;
                    break;
                }
            }
            if(!pipe_ok)
                return;
            
            std::vector<pid_t> pids;
            pids.reserve(n);
            bool all_ok=true;

            //fork出n个子进程
            for(std::size_t i=0;i<n&&all_ok;i++){
                auto& cmd_args=cmds[i].cmd_args;
                const auto& infile=cmds[i].infile;
                const auto& outfile=cmds[i].outfile;
                const bool is_append=cmds[i].is_append;

                std::vector<char*>argv;
                
                for(std::string &arg:cmd_args)
                    argv.push_back(arg.data());
                argv.push_back(nullptr);

                pid_t pid=fork();

                switch(pid){
                    case 0:{
                        // 子进程恢复默认信号
                        struct sigaction da={0};
                        da.sa_handler=SIG_DFL;
                        da.sa_flags=0;

                        if(sigemptyset(&da.sa_mask)==-1 ||
                            sigaction(SIGINT,&da,nullptr)==-1 ||
                            sigaction(SIGQUIT,&da,nullptr)==-1){
                            std::perror("sigaction\n");
                            _exit(126);
                        }

                        if(i > 0){
                            if(dup2(pipes[i-1][0], STDIN_FILENO)==-1){
                                std::perror("dup2\n");
                                _exit(1);
                            }
                        }

                        // 接上当前管道的写端（非最后一条命令）
                        if(i<n-1){
                            if(dup2(pipes[i][1], STDOUT_FILENO)==-1){
                                std::perror("dup2\n");
                                _exit(1);
                            }
                        }

                        // 关掉子进程继承的所有管道端口
                        for(std::size_t j=0; j+1<n;j++){
                            close(pipes[j][0]);
                            close(pipes[j][1]);     
                        }

                        // 输入重定向（第一条命令）
                        if(infile.has_value()){
                            int in_fd=open(infile->c_str(),O_RDONLY);
                            if(in_fd==-1){
                                std::perror(infile->c_str());
                                _exit(1);
                            }
                            if(in_fd!=STDIN_FILENO){
                                if(dup2(in_fd,STDIN_FILENO)==-1){
                                    std::perror("dup2\n");
                                    close(in_fd);
                                    _exit(1);
                                }
                                close(in_fd);
                            }
                        }

                        // 输出重定向（最后一条命令）
                        if(outfile.has_value()){
                            int flags=O_WRONLY|O_CREAT|(is_append?O_APPEND:O_TRUNC);
                            int out_fd=open(outfile->c_str(),flags,0666);
                            if(out_fd==-1){
                                std::perror(outfile->c_str());
                                _exit(1);
                            }
                            if(out_fd!=STDOUT_FILENO){
                                if(dup2(out_fd,STDOUT_FILENO)==-1){
                                    std::perror("dup2\n");
                                    close(out_fd);
                                    _exit(1);
                                }
                                close(out_fd);
                            }
                        }

                        if(execvp(argv[0], argv.data()) == -1){
                            int exec_error = errno;
                            std::fprintf(
                                stderr,
                                "toysh: %s: %s\n",
                                cmd_args[0].c_str(),
                                std::strerror(exec_error)
                            );
                            if(exec_error == ENOENT){
                                _exit(127);
                            }
                            _exit(126);
                        }
                        _exit(127);
                    }

                    case -1:{
                        std::perror("fork\n");
                        all_ok=false;
                        lstatus=1;
                        break;
                    }

                    default:{
                        //父进程记录子进程pid
                        pids.push_back(pid);
                        break;
                    }
                }
            }

            //父进程关闭所有管道端口
            for(std::size_t j= 0; j+1<n;j++){
                close(pipes[j][0]);
                close(pipes[j][1]);
            }

            //如果有后台，父进程不用等待，直接回到shell主循环
            if(is_background&&all_ok){
                lstatus=0;
                toysh::g_terminal_signal=0;
                return;
            }

            //等待所有子进程结束
            for(std::size_t i=0; i<pids.size();i++){
                int cstatus=0;
                bool succ=false;

                while(true){
                    pid_t result=waitpid(pids[i], &cstatus, 0);

                    if(result==pids[i]){
                        succ = true;
                        break;
                    }
                    if(result==-1 && errno==EINTR){
                        continue;
                    }
                    if(result==-1){
                        std::perror("waitpid\n");
                        lstatus = 1;
                        break;
                    }
                }

                // 只有所有子进程都成功 fork 时，才用最后一个子进程的退出码更新 lstatus；
                // 以最后一个子进程的退出码作为整条管道的退出状态
                if(all_ok && succ && i + 1==pids.size()){
                    if(WIFEXITED(cstatus)){
                        lstatus = WEXITSTATUS(cstatus);
                    }else if(WIFSIGNALED(cstatus)){
                        lstatus = 128 + WTERMSIG(cstatus);
                    }else{
                        lstatus = 1;
                    }
                }
            }

            toysh::g_terminal_signal = 0;
            return;
        }
        //整体逻辑和创建一个进程逻辑一样
    }
} 