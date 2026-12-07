#pragma once

#include <optional>
#include <string>
#include <vector>

//命令结构体，为后续的多段管道做准备
namespace toysh{

    struct Command {
        std::vector<std::string> cmd_args;
        std::optional<std::string> infile;
        std::optional<std::string> outfile;
        bool is_append=false;
    };

}