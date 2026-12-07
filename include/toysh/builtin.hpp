#pragma once

#include "toysh/cmd.hpp"

#include <filesystem>
#include <optional>
#include <vector>

namespace toysh {

    int handle_builtin(
        const std::vector<Command>& cmds,
        std::optional<std::filesystem::path>& previous_dir,
        int& last_status
    );

} 