#include <catch2/catch_test_macros.hpp>

#include "core/render/CjkFontChain.h"

using namespace f4cf::render::internal;
using enum CjkFont;

TEST_CASE("CjkFontChain: a CJK language's own Han shapes come first, every font in every chain")
{
    CHECK(cjkFontChain("ja") == CjkFontChain{ Japanese, SimplifiedChinese, TraditionalChinese, Korean });
    // the game's cn is Traditional Chinese
    CHECK(cjkFontChain("cn") == CjkFontChain{ TraditionalChinese, SimplifiedChinese, Japanese, Korean });
    CHECK(cjkFontChain("zhhant") == cjkFontChain("cn"));
    CHECK(cjkFontChain("zhhans") == CjkFontChain{ SimplifiedChinese, TraditionalChinese, Japanese, Korean });
    // Hanja are Traditional forms
    CHECK(cjkFontChain("ko") == CjkFontChain{ Korean, TraditionalChinese, SimplifiedChinese, Japanese });
}

TEST_CASE("CjkFontChain: any other language reads Simplified Chinese first")
{
    const CjkFontChain simplifiedFirst{ SimplifiedChinese, TraditionalChinese, Japanese, Korean };
    CHECK(cjkFontChain("en") == simplifiedFirst);
    CHECK(cjkFontChain("ru") == simplifiedFirst);
    CHECK(cjkFontChain("") == simplifiedFirst);
}

TEST_CASE("CjkFontChain: the CJK languages, which load the fonts up front")
{
    for (const auto language : { "ja", "cn", "zhhant", "zhhans", "ko" }) {
        CHECK(isCjkLanguage(language));
    }
    for (const auto language : { "en", "de", "esmx", "ptbr", "" }) {
        CHECK_FALSE(isCjkLanguage(language));
    }
}
