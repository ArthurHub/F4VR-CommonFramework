#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cfloat>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <string_view>
#include <thread>

#include <imgui.h>

#include "core/common/CommonUtils.h"
#include "core/imgui/ImGuiFonts.h"
#include "core/render/CjkFonts.h"

using namespace f4cf;
using Catch::Matchers::WithinAbs;

namespace
{
    // the size the framework draws its canvases with by default
    constexpr float FONT_SIZE = 24.0f;

    /**
     * An ImGui context with the canvas font loaded, as a canvas has it, with no renderer: the flag of a
     * renderer that takes ImGui's texture requests, so the font is rasterized at each size it is drawn at.
     */
    struct TestFonts
    {
        TestFonts()
        {
            ImGui::CreateContext();
            ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
            imgui::internal::loadCanvasFont(FONT_SIZE);
        }

        ~TestFonts()
        {
            ImGui::DestroyContext();
        }
    };

    bool windowsHasCjkFonts()
    {
        const char* windows = std::getenv("WINDIR");
        return windows && std::filesystem::exists(std::filesystem::path(windows) / "Fonts" / "msyh.ttc");
    }

    /**
     * Loads the CJK fonts on the pool and waits for them, a few seconds at most, then takes them into the faces, as the layer does
     * before a frame.
     */
    bool loadCjkFonts()
    {
        render::internal::CjkFonts::get().requestLoad();
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!render::internal::CjkFonts::get().ready() && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        imgui::internal::updateCanvasCjkFonts();
        return render::internal::CjkFonts::get().ready();
    }

    // the names of a face's sources: its own font, the CJK trigger, then the CJK fonts
    std::string_view sourceName(ImFont* font, const int index)
    {
        return index < font->Sources.Size ? std::string_view(font->Sources[index]->Name) : std::string_view();
    }

    float widthOf(ImFont* font, const char* text)
    {
        return font->CalcTextSizeA(FONT_SIZE, FLT_MAX, 0.0f, text).x;
    }
}

TEST_CASE("ImGui fonts: the canvas font has a regular, a bold and an italic face")
{
    const TestFonts fonts;
    ImFont* regular = imgui::canvasFont(imgui::FontStyle::Regular);
    ImFont* bold = imgui::canvasFont(imgui::FontStyle::Bold);
    ImFont* italic = imgui::canvasFont(imgui::FontStyle::Italic);
    REQUIRE(regular);
    REQUIRE(bold);
    REQUIRE(italic);

    // the regular face is ImGui's default font
    CHECK(regular == ImGui::GetIO().Fonts->Fonts[0]);
    CHECK(bold != regular);
    CHECK(italic != regular);
    CHECK(widthOf(bold, "Weight") > widthOf(regular, "Weight"));
}

TEST_CASE("ImGui fonts: a word in bold or italic is as large as the words around it, on their line")
{
    const TestFonts fonts;
    // copied, as baking another face may move the regular one's
    ImFontBaked* regular = imgui::canvasFont(imgui::FontStyle::Regular)->GetFontBaked(FONT_SIZE);
    const float regularAscent = regular->Ascent;
    const float regularDescent = regular->Descent;
    const ImFontGlyph regularCapital = *regular->FindGlyph('H');

    for (const auto style : { imgui::FontStyle::Bold, imgui::FontStyle::Italic }) {
        ImFontBaked* face = imgui::canvasFont(style)->GetFontBaked(FONT_SIZE);
        CHECK(common::fEqual(face->Ascent, regularAscent));
        CHECK(common::fEqual(face->Descent, regularDescent));

        // a capital's top and bottom, within a pixel of the rounding of its raster
        const ImFontGlyph* capital = face->FindGlyph('H');
        CHECK_THAT(capital->Y0, WithinAbs(regularCapital.Y0, 1.0));
        CHECK_THAT(capital->Y1, WithinAbs(regularCapital.Y1, 1.0));
    }
}

TEST_CASE("ImGui fonts: a CJK character is a blank one em wide until the CJK fonts load, then their glyph, as wide")
{
    if (!windowsHasCjkFonts()) {
        SKIP("this Windows has no Microsoft YaHei");
    }
    if (render::internal::CjkFonts::get().ready()) {
        // the fonts stay loaded for the process: ctest runs each test in a process of its own
        SKIP("an earlier test of this process loaded the CJK fonts");
    }
    const TestFonts fonts;
    ImFont* regular = imgui::canvasFont(imgui::FontStyle::Regular);
    // Roboto's em is 2048 of the 2400 units from its ascent to its descent, which ImGui sizes it by
    const float em = FONT_SIZE * 2048.0f / 2400.0f;

    const ImFontGlyph* blank = regular->GetFontBaked(FONT_SIZE)->FindGlyph(U'设'); // 设
    REQUIRE(blank);
    CHECK_FALSE(blank->Visible);
    CHECK_THAT(blank->AdvanceX, WithinAbs(em, 0.01));

    REQUIRE(loadCjkFonts());
    CHECK(regular->Sources.Size == 6);
    const ImFontGlyph* glyph = regular->GetFontBaked(FONT_SIZE)->FindGlyph(U'设');
    REQUIRE(glyph);
    CHECK(glyph->Visible);
    CHECK_THAT(glyph->AdvanceX, WithinAbs(em, 0.5));
    // a letter of the face's own font is still its own
    CHECK(regular->GetFontBaked(FONT_SIZE)->FindGlyph('H')->SourceIdx == 0);
}

TEST_CASE("ImGui fonts: the bold face takes the CJK fonts' bold files, and the italic face their regular ones")
{
    if (!windowsHasCjkFonts()) {
        SKIP("this Windows has no Microsoft YaHei");
    }
    const TestFonts fonts;
    render::internal::CjkFonts::get().setLanguage("en");
    REQUIRE(loadCjkFonts());

    CHECK(sourceName(imgui::canvasFont(imgui::FontStyle::Regular), 2) == "msyh.ttc");
    CHECK(sourceName(imgui::canvasFont(imgui::FontStyle::Bold), 2) == "msyhbd.ttc");
    CHECK(sourceName(imgui::canvasFont(imgui::FontStyle::Italic), 2) == "msyh.ttc");
}

TEST_CASE("ImGui fonts: a new language reorders the CJK fonts of every face")
{
    if (!windowsHasCjkFonts()) {
        SKIP("this Windows has no Microsoft YaHei");
    }
    const TestFonts fonts;
    render::internal::CjkFonts::get().setLanguage("en");
    REQUIRE(loadCjkFonts());
    ImFont* regular = imgui::canvasFont(imgui::FontStyle::Regular);
    CHECK(sourceName(regular, 2) == "msyh.ttc");

    render::internal::CjkFonts::get().setLanguage("ja");
    imgui::internal::updateCanvasCjkFonts();
    CHECK(regular->Sources.Size == 6);
    CHECK(sourceName(regular, 2) == "YuGothM.ttc");
    CHECK(sourceName(imgui::canvasFont(imgui::FontStyle::Bold), 2) == "YuGothB.ttc");
    const ImFontGlyph* glyph = regular->GetFontBaked(FONT_SIZE)->FindGlyph(U'直'); // 直
    REQUIRE(glyph);
    CHECK(glyph->Visible);
}
