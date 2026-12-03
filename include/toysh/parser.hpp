#pragma once

#include <string>
#include <vector>

namespace toysh{

std::vector<std::string> tokenize(const std::string& line);
        
} // namespace toysh