#pragma once
#include <string>

struct CompatibilityResult {
    bool supported;
    std::string message;
};

CompatibilityResult check_format_support(const std::string& extension, int current_tier);