#pragma once
#include <algorithm>
#include <cctype>
#include <string>

using String = std::string;

inline String ToLower(String InText) {
    std::transform(InText.begin(), InText.end(), InText.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return InText;
}
