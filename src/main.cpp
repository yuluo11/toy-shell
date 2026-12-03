#include<iostream>
#include<string>
#include<cerrno>
#include<cstdio>
#include<cstring>
#include<sstream>
#include<vector>
#include<filesystem>
#include<optional>
#include<array>
#include<utility>

#include<signal.h>
#include<sys/types.h>
#include<sys/wait.h>
#include<unistd.h>
#include<fcntl.h>


//这里要考虑可重入问题不能用cont，cerr等
namespace{
    volatile sig_atomic_t g_terminal_signal = 0;
    volatile sig_atomic_t g_child_signal = 0;
    
    //处理SIGINT和SIGQUIT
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

//命令结构体，为后续的多段管道做准备
struct Command{
    std::vector<std::string>cmd_args;
    std::optional<std::string>infile,outfile;
    bool is_append=false;
};

namespace fs=std::filesystem;

std::optional<fs::path>pre_dir;

int lstatus=0;

//这里没有用argc，argv是因为我这是简易版shell没有-c -p这些功能，只需要简单的交互
int main(){ 
    struct sigaction sa={0};
    sa.sa_handler=sigsegvHandler;
    sa.sa_flags=0;
    
    if(sigemptyset(&sa.sa_mask)==-1){
        std::perror("sigemptyst");
        return 1;
    }

    if (sigaction(SIGINT, &sa, nullptr) == -1) {
        std::perror("sigaction(SIGINT)");
        return 1;
    }

    if (sigaction(SIGQUIT, &sa, nullptr) == -1) {
        std::perror("sigaction(SIGQUIT)");
        return 1;
    }

    struct sigaction csa={0};
    csa.sa_handler=sigchldHandler;
    csa.sa_flags=SA_NOCLDSTOP;
    if (sigemptyset(&csa.sa_mask)==-1){
        std::perror("sigemptyset");
        return 1;
    }

    if (sigaction(SIGCHLD, &csa, nullptr)==-1){
        std::perror("sigaction(SIGCHLD)");
        return 1;
    }

    while(1){

        if(g_child_signal!=0)
            reap_background_chlid();

        std::cout<<"toysh> "<<std::flush;
        std::string line;

        if(!getline(std::cin,line)){

            //这里ctrl+c可能会终止getline，此时要清除iostream状态码
            if (g_terminal_signal!=0||g_child_signal!=0) {
                std::cin.clear();
                g_terminal_signal = 0;
                continue;
            }
            
            //正常的EOF不算错误
            if (std::cin.eof()) {
                break;
            }

            std::cerr << "toysh: failed to read input\n";
            return 1;
        }
        

        if (g_terminal_signal != 0) {
            g_terminal_signal = 0;
            continue;
        }

        //用户输入补空格
        std::string space_line;

        for(std::size_t i=0;i<line.size();i++){
            if(line[i]=='>' && i+1<line.size() &&line[i+1]=='>'){
                space_line+=" >> ";
                ++i;
            }else if(line[i]=='>'||line[i]=='<'||line[i]=='|'||line[i]=='&'){
                space_line+=' ';
                space_line+=line[i];
                space_line+=' ';
            }else{
                space_line+=line[i];
            }
        }
        
        
        if(line.empty())
            continue;
        
        std::istringstream is(space_line);
        std::vector<std::string> tokens;
        std::string token;

        //分词
        for(std::string word;is>>word;)
            tokens.push_back(std::move(word));

        //判空
        if(tokens.empty())
            continue;

        //解析重定向，管道，后台
        std::vector<Command> cmds;
        Command cur_cmd;
        bool is_background=false;
        const char* syntax_error = nullptr;

        const auto is_op=[](const std::string& token) {
            return token=="<"||token==">"||token ==">>"||
                    token =="|"|| token=="&";
        };

        for(std::size_t i=0;i<tokens.size();i++){
            const auto & token=tokens[i];

            if(!is_op(token)){
                cur_cmd.cmd_args.push_back(token);  
                continue;
            }

            if (token=="&") {
                //&只能出现在整条命令最后
                if(i!=tokens.size()-1){
                    syntax_error="'&' must appear at the end";
                    break;
                }

                is_background=true;
                continue;
            }
            if(token=="|"){

                if(cur_cmd.cmd_args.empty()){
                    syntax_error="expected a command before '|'";
                    break;
                }
                //这里我只实现重定向两端的功能
                if(!cmds.empty()&&cur_cmd.infile.has_value()){
                    syntax_error="input redirection only allowed on first command";
                    break;
                }

                if(cur_cmd.outfile.has_value()){
                    syntax_error="output redirection only allowed on last command";
                    break;
                }

                cmds.push_back(std::move(cur_cmd));
                cur_cmd=Command{};
                continue;
            }
            if(i+1==tokens.size()|| is_op(tokens[i+1])){
                syntax_error="expected a filename after redirection operator";
                break;
            }

            const bool is_in=token=="<";
            auto& file=is_in?cur_cmd.infile:cur_cmd.outfile;

            //防止重复重定向
            if(file.has_value()){
                syntax_error=is_in?"duplicate input redirection":"duplicate output redirection";
                break;
            }

            file=tokens[++i];

            //判断是否追加
            if(!is_in)
                cur_cmd.is_append=(token==">>");
        }

        if (syntax_error == nullptr) {
            if (cur_cmd.cmd_args.empty()){
                 syntax_error="missing command";
            }else{
                cmds.push_back(std::move(cur_cmd));
            }
        }

        if (syntax_error != nullptr) {
            std::cerr<<syntax_error<<'\n';
            lstatus=2;
            continue;
        }

        //处理内置命令
        if(cmds.size()==1&&cmds[0].cmd_args[0]=="exit")
            break;
        
        if(cmds.size()==1&&cmds[0].cmd_args[0]=="cd"){
            if(cmds[0].cmd_args.size()!=2){
                std::cerr<<"cd: expected one argument\n";
                lstatus=2;
                continue;
            }
            const bool go_back=cmds[0].cmd_args[1]=="-";

            if(go_back&&!pre_dir){
                std::cerr<<"cd: no previous dir\n";
                lstatus=1;
                continue;
            }

            const fs::path target=go_back?*pre_dir:fs::path(cmds[0].cmd_args[1]);

            //关闭异常抛出
            std::error_code ec;
            const fs::path cur_dir=fs::current_path(ec);

            if(ec){
                std::cerr<<"cd cannot get current dir\n";
                lstatus=1;
                continue;
            }

            if(chdir(target .c_str())==-1){
                std::perror("cd");
                lstatus=1;
                continue;
            }

            pre_dir=cur_dir;
            lstatus=0;

            if (go_back) {
            std::cout << target.string() << '\n';
            }

            continue;
        }

        if(cmds.size()>1){
            const std::size_t n=cmds.size();
            std::vector<std::array<int, 2>> pipes(n - 1);
            bool pipe_ok=true;

            //创建n-1个管道
            for(std::size_t i=0;i<n-1;i++){
                if(pipe(pipes[i].data())==-1){
                    std::perror("pipe");
                    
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
                continue;
            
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
                            std::perror("sigaction");
                            _exit(126);
                        }

                        if(i > 0){
                            if(dup2(pipes[i-1][0], STDIN_FILENO)==-1){
                                std::perror("dup2");
                                _exit(1);
                            }
                        }

                        // 接上当前管道的写端（非最后一条命令）
                        if(i<n-1){
                            if(dup2(pipes[i][1], STDOUT_FILENO)==-1){
                                std::perror("dup2");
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
                                    std::perror("dup2");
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
                                    std::perror("dup2");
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
                        std::perror("fork");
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
                g_terminal_signal=0;
                continue;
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
                        std::perror("waitpid");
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

            g_terminal_signal = 0;
            continue;
        }
        //整体逻辑和创建一个进程逻辑一样
        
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
            continue;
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

                break;
            }
        }
    }
    return lstatus;
}   