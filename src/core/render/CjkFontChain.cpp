#include "CjkFontChain.h"

namespace f4cf::render::internal
{
    /**
     * The order the CJK fonts are asked for a character in a language, lower case as common::Texts gives it: the
     * language's own Han shapes first. The game's cn is Traditional Chinese; ko puts Traditional next, as Hanja are
     * Traditional forms. Any other language reads Simplified first.
     */
    CjkFontChain cjkFontChain(const std::string_view language)
    {
        using enum CjkFont;
        if (language == "ja") {
            return { Japanese, SimplifiedChinese, TraditionalChinese, Korean };
        }
        if (language == "cn" || language == "zhhant") {
            return { TraditionalChinese, SimplifiedChinese, Japanese, Korean };
        }
        if (language == "ko") {
            return { Korean, TraditionalChinese, SimplifiedChinese, Japanese };
        }
        return { SimplifiedChinese, TraditionalChinese, Japanese, Korean };
    }

    /**
     * Whether a language's text is Chinese, Japanese or Korean, which the CJK fonts are loaded for up front.
     */
    bool isCjkLanguage(const std::string_view language)
    {
        return language == "ja" || language == "cn" || language == "zhhant" || language == "zhhans" || language == "ko";
    }
}
