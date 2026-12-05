#pragma once

#include "toysh/cmd.hpp"

#include <vector>

namespace toysh {

    void exec_single_cmd(
        std::vector<Command>& cmds,
        bool is_background,
        int& lstatus
    );

} 