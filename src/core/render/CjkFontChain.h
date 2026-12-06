#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace f4cf::render::internal
{
    /**
     * A CJK font of Windows the framework falls back to, by the Han shapes it draws. Only Korean has Hangul, and the
     * Japanese and Korean fonts lack many Han characters, so every chain holds all four.
     */
    enum class CjkFont : std::uint8_t
    {
        Japanese,
        SimplifiedChinese,
        TraditionalChinese,
        Korean,
    };

    using CjkFontChain = std::array<CjkFont, 4>;

    CjkFontChain cjkFontChain(std::string_view language);
    bool isCjkLanguage(std::string_view language);
}
