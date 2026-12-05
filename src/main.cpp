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

#include "toysh/cmd.hpp"
#include "toysh/parser.hpp"
#include "toysh/sig_handler.hpp"
#include "toysh/exec.hpp"


#include<signal.h>
#include<sys/types.h>
#include<sys/wait.h>
#include<unistd.h>
#include<fcntl.h>

namespace fs=std::filesystem;

std::optional<fs::path>pre_dir;

int lstatus=0;

//这里没有用argc，argv是因为我这是简易版shell没有-c -p这些功能，只需要简单的交互
int main(){ 
    struct sigaction sa={0};
    sa.sa_handler=toysh::sigsegvHandler;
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
    csa.sa_handler=toysh::sigchldHandler;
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

        if(toysh::g_child_signal!=0)
            toysh::reap_background_chlid();

        std::cout<<"toysh> "<<std::flush;
        std::string line;

        if(!getline(std::cin,line)){

            //这里ctrl+c可能会终止getline，此时要清除iostream状态码
            if (toysh::g_terminal_signal!=0||toysh::g_child_signal!=0) {
                std::cin.clear();
                toysh::g_terminal_signal = 0;
                continue;
            }
            
            //正常的EOF不算错误
            if (std::cin.eof()) {
                break;
            }

            std::cerr << "toysh: failed to read input\n";
            return 1;
        }
        

        if (toysh::g_terminal_signal != 0) {
            toysh::g_terminal_signal = 0;
            continue;
        }

        //解析命令行
        std::vector<std::string> tokens = toysh::tokenize(line);
        
        //判空
        if(tokens.empty())
            continue;

        //解析重定向，管道，后台
        std::vector<toysh::Command> cmds;
        bool is_background=false;
        const char* syntax_error = nullptr;

        toysh::parse_tokens(tokens, cmds, is_background, syntax_error);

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

            if(chdir(target.c_str())==-1){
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

        if (cmds.size() > 1) {
            toysh::exec_pipeline(cmds, is_background, lstatus);
            continue;
        }
        
        //单命令执行
        toysh::exec_single_cmd(cmds,is_background,lstatus);
    }
    return lstatus;
}   