#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <thread>

#include "core/render/CjkFonts.h"

using namespace f4cf::render::internal;

namespace f4cf::render::internal
{
    // Roboto-Medium.ttf, embedded by the build
    extern const std::uint8_t TEXT_FONT_TTF[];
    extern const std::size_t TEXT_FONT_TTF_SIZE;
}

namespace
{
    bool windowsHasCjkFonts()
    {
        const char* windows = std::getenv("WINDIR");
        return windows && std::filesystem::exists(std::filesystem::path(windows) / "Fonts" / "msyh.ttc");
    }

    /**
     * Waits for the load the pool runs, a few seconds at most.
     */
    bool waitReady()
    {
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!CjkFonts::get().ready() && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return CjkFonts::get().ready();
    }
}

TEST_CASE("CjkFonts: the embedded Roboto's tables read as a TrueType font")
{
    const auto tables = readFontTables(std::span(TEXT_FONT_TTF, TEXT_FONT_TTF_SIZE));
    REQUIRE(tables);
    CHECK(tables->unitsPerEm == 2048);
    CHECK(tables->trueTypeOutlines);
}

TEST_CASE("CjkFonts: Windows' fonts load on the pool, ordered by the language and reordered by a new one")
{
    if (!windowsHasCjkFonts()) {
        SKIP("this Windows has no Microsoft YaHei");
    }

    auto& fonts = CjkFonts::get();
    fonts.setLanguage("ja");
    CHECK(fonts.languageIsCjk());
    fonts.requestLoad();
    REQUIRE(waitReady());

    const auto regular = fonts.fonts(false);
    REQUIRE(regular.size() == 4);
    CHECK(regular[0].font == CjkFont::Japanese);
    CHECK(regular[0].name == "YuGothM.ttc");
    for (const auto& file : regular) {
        CHECK(file.tables.trueTypeOutlines);
        CHECK_FALSE(file.bytes.empty());
    }
    CHECK(fonts.fonts(true)[0].name == "YuGothB.ttc");

    const auto before = fonts.generation();
    fonts.setLanguage("cn");
    CHECK(fonts.generation() != before);
    CHECK(fonts.fonts(false)[0].name == "msjhbd.ttc");

    // English after German orders the same, so nothing rebuilds
    fonts.setLanguage("de");
    const auto german = fonts.generation();
    fonts.setLanguage("en");
    CHECK(fonts.generation() == german);
    CHECK_FALSE(fonts.languageIsCjk());
}
