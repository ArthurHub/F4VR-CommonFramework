#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <thread>
#include <vector>

#include <d3d11.h>
#include <wrl/client.h>

#include "core/render/CjkFonts.h"
#include "core/render/TextFont.h"

using namespace f4cf;
using Microsoft::WRL::ComPtr;

namespace
{
    /**
     * The quads text lays out once every glyph it asks for is drawn and packed into the atlas, as the
     * render thread packs them before it lays out a frame.
     */
    std::vector<render::internal::GlyphQuad> laidOut(const std::string_view text)
    {
        render::measureText(text, 1.0f);
        render::internal::waitForGlyphs();
        render::internal::AtlasChanges changes;
        render::internal::takeAtlasChanges(changes);
        std::vector<render::internal::GlyphQuad> quads;
        render::internal::layoutText(text, 1000.0f, quads);
        return quads;
    }

    bool windowsHasCjkFonts()
    {
        const char* windows = std::getenv("WINDIR");
        return windows && std::filesystem::exists(std::filesystem::path(windows) / "Fonts" / "msyh.ttc");
    }

    /**
     * Waits for the CJK fonts the pool loads, a few seconds at most.
     */
    bool waitForCjkFonts()
    {
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!render::internal::CjkFonts::get().ready() && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return render::internal::CjkFonts::get().ready();
    }
}

TEST_CASE("TextFont: a shelf packer fills a shelf left to right, then starts one under it, and refuses what runs off")
{
    render::internal::ShelfPacker packer(100, 50, 2, 10, 8);

    CHECK(packer.place(30, 20) == std::pair<std::uint32_t, std::uint32_t>{ 10, 0 });
    CHECK(packer.place(30, 10) == std::pair<std::uint32_t, std::uint32_t>{ 42, 0 });
    // no room left on the first shelf, which is as tall as its tallest
    CHECK(packer.place(40, 10) == std::pair<std::uint32_t, std::uint32_t>{ 0, 22 });
    CHECK_FALSE(packer.place(101, 1));
    CHECK_FALSE(packer.place(70, 20));

    packer.reset();
    CHECK(packer.place(30, 20) == std::pair<std::uint32_t, std::uint32_t>{ 10, 0 });
}

TEST_CASE("TextFont: Cyrillic and Polish letters are the font's own, and a character it lacks measures as '?'")
{
    const float question = render::measureText("?", 1.0f);
    REQUIRE(question > 0.0f);

    CHECK(render::measureText("\xD0\x96", 1.0f) != question); // Ж
    CHECK(render::measureText("\xC5\x81", 1.0f) != question); // Ł
    CHECK(render::measureText("\xE0\xB8\x81", 1.0f) == question); // Thai ก, in no face
    CHECK(render::measureText("HH", 1.0f) > render::measureText("H", 1.0f));
}

TEST_CASE("TextFont: a glyph drawn as text needs it is laid out from its place in the atlas")
{
    const auto quads = laidOut("\xD0\x92\xD0\xAB\xD0\x99"); // ВЫЙ
    REQUIRE(quads.size() == 3);
    for (const auto& quad : quads) {
        CHECK(quad.u0 < quad.u1);
        CHECK(quad.v0 < quad.v1);
        CHECK(quad.u1 <= 1.0f);
        CHECK(quad.v1 <= 1.0f);
    }
    CHECK(quads[0].x1 <= quads[1].x1);

    // nothing new was drawn since, so there is nothing to upload
    render::internal::AtlasChanges changes;
    CHECK_FALSE(render::internal::takeAtlasChanges(changes));
}

TEST_CASE("TextFont: a new glyph's image is handed over once, in its place in the atlas")
{
    render::measureText("\xD0\xAE", 1.0f); // Ю
    render::internal::waitForGlyphs();

    render::internal::AtlasChanges changes;
    REQUIRE(render::internal::takeAtlasChanges(changes));
    REQUIRE_FALSE(changes.uploads.empty());
    const auto& atlas = render::internal::fontAtlas();
    for (const auto& upload : changes.uploads) {
        CHECK(upload.x + upload.width <= atlas.width);
        CHECK(upload.y + upload.height <= atlas.height);
        CHECK(upload.texels.size() == static_cast<std::size_t>(upload.width) * upload.height);
    }
    CHECK_FALSE(render::internal::takeAtlasChanges(changes));
}

TEST_CASE("TextFont: the atlas's texel format lets the GPU generate its mips, as the renderer asks")
{
    ComPtr<ID3D11Device> device;
    REQUIRE(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, nullptr)));
    UINT support = 0;
    REQUIRE(SUCCEEDED(device->CheckFormatSupport(DXGI_FORMAT_R8_UNORM, &support)));
    CHECK((support & D3D11_FORMAT_SUPPORT_MIP_AUTOGEN) != 0);
    CHECK((support & D3D11_FORMAT_SUPPORT_RENDER_TARGET) != 0);
}

TEST_CASE("TextFont: a CJK character is a blank one em wide until the CJK fonts load, then their glyph, as wide")
{
    if (!windowsHasCjkFonts()) {
        SKIP("this Windows has no Microsoft YaHei");
    }
    using Catch::Matchers::WithinAbs;
    if (render::internal::CjkFonts::get().ready()) {
        // the fonts stay loaded for the process: ctest runs each test in a process of its own
        SKIP("an earlier test of this process loaded the CJK fonts");
    }

    const auto version = render::textFontVersion();
    const auto blank = render::measureTextRun("\xE8\xAE\xBE", 1.0f); // 设
    CHECK_FALSE(blank.hasInk);
    // Roboto's em is 2048 of its units, and its capitals 1456
    CHECK_THAT(blank.advance, WithinAbs(2048.0 / 1456.0, 0.01));

    REQUIRE(waitForCjkFonts());
    const auto glyph = render::measureTextRun("\xE8\xAE\xBE", 1.0f);
    CHECK(glyph.hasInk);
    CHECK_THAT(glyph.advance, WithinAbs(blank.advance, 0.01));
    CHECK(render::textFontVersion() != version);

    // drawn from the atlas, beside a letter of the main font
    CHECK(laidOut("A\xE8\xAE\xBE").size() == 2);
}

TEST_CASE("TextFont: a new language reorders the CJK fonts, and their glyphs are read again")
{
    if (!windowsHasCjkFonts()) {
        SKIP("this Windows has no Microsoft YaHei");
    }

    render::measureText("\xE8\xAE\xBE", 1.0f);
    REQUIRE(waitForCjkFonts());
    CHECK(laidOut("\xE7\x9B\xB4").size() == 1); // 直, whose shape differs by language

    const auto version = render::textFontVersion();
    render::internal::CjkFonts::get().setLanguage("ja");
    CHECK(laidOut("\xE7\x9B\xB4").size() == 1);
    CHECK(render::textFontVersion() != version);
}
