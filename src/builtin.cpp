#include "toysh/builtin.hpp"

#include <cstdio>
#include <iostream>
#include <unistd.h>

namespace toysh{
    namespace fs=std::filesystem;

    //处理内置命令
    int handle_builtin(
        const std::vector<Command>& cmds,
        std::optional<std::filesystem::path>& pre_dir,
        int& lstatus
    ){
        
        if(cmds.size()==1&&cmds[0].cmd_args[0]=="exit")
            return 2;
        
        if(cmds.size()==1&&cmds[0].cmd_args[0]=="cd"){
            if(cmds[0].cmd_args.size()!=2){
                std::cerr<<"cd: expected one argument\n";
                lstatus=2;
                return 1;
            }

            const bool go_back=cmds[0].cmd_args[1]=="-";

            if(go_back&&!pre_dir){
                std::cerr<<"cd: no previous dir\n";
                lstatus=1;
                return 1;
            }

            const fs::path target=go_back?*pre_dir:fs::path(cmds[0].cmd_args[1]);

            //关闭异常抛出
            std::error_code ec;
            const fs::path cur_dir=fs::current_path(ec);

            if(ec){
                std::cerr<<"cd cannot get current dir\n";
                lstatus=1;
                return 1;
            }

            if(chdir(target.c_str())==-1){
                std::perror("cd");
                lstatus=1;
                return 1;
            }

            pre_dir=cur_dir;
            lstatus=0;

            if (go_back) {
            std::cout << target.string() << '\n';
            }
            return 1;
        }
        return 0;
    }
}

