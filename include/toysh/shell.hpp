#pragma once

#include <filesystem>
#include <optional>

namespace toysh{

    class Shell{
    public:
        int run();

    private:
        std::optional<std::filesystem::path> pre_dir;
        int lstatus=0;
    };
}