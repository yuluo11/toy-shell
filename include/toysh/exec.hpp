#pragma once

#include "toysh/cmd.hpp"

#include <vector>

namespace toysh {
    //单条命令
    void exec_single_cmd(
        std::vector<Command>& cmds,
        bool is_background,
        int& lstatus
    );
    //多段管道
    void exec_pipeline(
        std::vector<Command>& cmds,
        bool is_background,
        int& lstatus
    );
} 