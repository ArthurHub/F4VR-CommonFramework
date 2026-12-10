#pragma once

#include <cstddef>
#include <string_view>

namespace f4cf::common
{
    bool isCjk(char32_t c);
    bool containsCjk(std::string_view text);
    bool breaksBetweenCharacters(char32_t c);
    std::size_t nextLineBreak(std::string_view text, std::size_t start);
}
