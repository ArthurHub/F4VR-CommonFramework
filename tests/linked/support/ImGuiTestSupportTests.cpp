#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>

#include <imgui.h>

#include "ImGuiTestContext.h"
#include "ImGuiTestRender.h"
#include "core/imgui/controls/Controls.h"

using namespace f4cf;

namespace
{
    constexpr ImVec2 DISPLAY(400.0f, 200.0f);
    constexpr float SUPERSAMPLE = 1.5f;
    constexpr ImVec2 AWAY(-100.0f, -100.0f);

    std::array<int, 3> pixelAt(const test::Image& image, const int x, const int y)
    {
        const auto* pixel = &image.rgb[(static_cast<std::size_t>(y) * image.width + x) * 3];
        return { pixel[0], pixel[1], pixel[2] };
    }

    /**
     * Whether a pixel is a color to within one step of each channel, as the blend rounds.
     */
    bool closeTo(const std::array<int, 3>& pixel, const std::array<float, 3>& color)
    {
        for (int i = 0; i < 3; ++i) {
            if (std::abs(pixel[i] - static_cast<int>(std::lround(color[i]))) > 1) {
                return false;
            }
        }
        return true;
    }
}

TEST_CASE("ImGui test support: a canvas frame is drawn as the layer draws it, and rasterized at the supersample")
{
    const test::ImGuiTestContext context(DISPLAY, std::nullopt, SUPERSAMPLE);
    std::optional<ImVec2> contentStart;
    test::drawCanvasFrame(
        [&contentStart] {
            contentStart = ImGui::GetCursorScreenPos();
            ImGui::TextUnformatted("Text");
        },
        AWAY);

    // the content starts inside the border and the padding, within the pixel ImGui truncates the window's place to and
    // the one it truncates the content child's to
    const auto& theme = imgui::controls::get().theme();
    const float inset = (theme.panelBorderUnits + theme.panelPaddingUnits) * imgui::CANVAS_PIXELS_PER_UNIT;
    REQUIRE(contentStart);
    CHECK(std::abs(contentStart->x - inset) < 2.0f);
    CHECK(std::abs(contentStart->y - inset) < 2.0f);
    CHECK(context.errors.empty());

    const auto image = test::rasterize(*ImGui::GetDrawData());
    CHECK(image.width == 600);
    CHECK(image.height == 300);
    // the world past the rounded corner, and the theme's glass over it in the middle, away from the text
    CHECK(pixelAt(image, 0, 0) == std::array<int, 3>{ test::WORLD[0], test::WORLD[1], test::WORLD[2] });
    const auto glass = [&](const int channel, const float of) {
        return of * 255.0f * theme.glass.a + static_cast<float>(test::WORLD[channel]) * (1.0f - theme.glass.a);
    };
    CHECK(closeTo(pixelAt(image, 300, 240), { glass(0, theme.glass.r), glass(1, theme.glass.g), glass(2, theme.glass.b) }));
}

TEST_CASE("ImGui test support: a texture that is not ImGui's own is read through the sampler, by its id")
{
    const test::ImGuiTestContext context(DISPLAY);
    constexpr auto IMAGE_ID = static_cast<ImTextureID>(42);
    test::drawCanvasFrame(
        [] {
            ImGui::GetWindowDrawList()->AddImage(IMAGE_ID, ImVec2(100.0f, 50.0f), ImVec2(200.0f, 150.0f));
        },
        AWAY);

    const auto red = test::rasterize(*ImGui::GetDrawData(), [](const ImTextureID texture, float, float) {
        return texture == IMAGE_ID ? std::array{ 255.0f, 0.0f, 0.0f, 1.0f } : std::array{ 0.0f, 0.0f, 0.0f, 0.0f };
    });
    CHECK(pixelAt(red, 150, 100) == std::array{ 255, 0, 0 });

    // with no sampler, the image's corners' color alone: ImGui's white
    const auto plain = test::rasterize(*ImGui::GetDrawData());
    CHECK(pixelAt(plain, 150, 100) == std::array{ 255, 255, 255 });
}
