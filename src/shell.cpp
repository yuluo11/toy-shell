#include "toysh/shell.hpp"

#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "toysh/builtin.hpp"
#include "toysh/cmd.hpp"
#include "toysh/exec.hpp"
#include "toysh/jobs.hpp"
#include "toysh/lexer.hpp"
#include "toysh/parser.hpp"
#include "toysh/sig_handler.hpp"

#include <signal.h>
#include <unistd.h>

namespace toysh{

    int Shell::run(){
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

            std::error_code cwd_error;
            const std::filesystem::path cwd = std::filesystem::current_path(cwd_error);
            std::string prompt_cwd = "toysh";
            if (!cwd_error) {
                prompt_cwd = cwd.string();
                const char* home_env = std::getenv("HOME");
                if (home_env != nullptr) {
                    const std::string home(home_env);
                    if (prompt_cwd == home) {
                        prompt_cwd = "~";
                    } else if (!home.empty() &&
                               prompt_cwd.size() > home.size() &&
                               prompt_cwd.compare(0, home.size(), home) == 0 &&
                               prompt_cwd[home.size()] == '/') {
                        prompt_cwd = "~" + prompt_cwd.substr(home.size());
                    }
                }
            }
            std::cout<<prompt_cwd<<" $ "<<std::flush;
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
            int builtin_result =toysh::handle_builtin(cmds, pre_dir, lstatus);

            if (builtin_result == 2)
                break;


            if (builtin_result == 1)
                continue;


            if (cmds.size() > 1) {
                toysh::exec_pipeline(cmds, is_background, lstatus);
                continue;
            }
            
            //单命令执行
            toysh::exec_single_cmd(cmds,is_background,lstatus);
        }
        return lstatus;
    }
}