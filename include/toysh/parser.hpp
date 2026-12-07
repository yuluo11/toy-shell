#pragma once

#include "toysh/cmd.hpp"

#include<optional>
#include <string>
#include <vector>

namespace toysh{

    void parse_tokens(
    const std::vector<std::string>& tokens,
    std::vector<Command>& cmds,
    bool& is_background,
    const char*& syntax_error
    );

} 