#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <cmath>

#include "flat/imgui/ImGuiCursorLogic.h"

using Catch::Matchers::WithinAbs;
using f4cf::imgui::internal::canvasUnderCursor;
using f4cf::imgui::internal::cursorFromStick;
using f4cf::imgui::internal::ScreenPoint;
using f4cf::imgui::internal::ScreenRect;
using f4cf::imgui::internal::wheelFromStick;

TEST_CASE("the cursor on a canvas is measured from its top left corner", "[imgui][cursor]")
{
    const std::array canvases{ ScreenRect{ .left = 100.0f, .top = 50.0f, .width = 400.0f, .height = 300.0f } };
    const auto hit = canvasUnderCursor(canvases, 150.0f, 80.0f);
    REQUIRE(hit);
    CHECK(hit->index == 0);
    CHECK_THAT(hit->x, WithinAbs(50.0f, 1e-4));
    CHECK_THAT(hit->y, WithinAbs(30.0f, 1e-4));
}

TEST_CASE("the cursor off every canvas is on none", "[imgui][cursor]")
{
    const std::array canvases{ ScreenRect{ .left = 100.0f, .top = 50.0f, .width = 400.0f, .height = 300.0f } };
    CHECK_FALSE(canvasUnderCursor(canvases, 99.0f, 80.0f));
    CHECK_FALSE(canvasUnderCursor(canvases, 150.0f, 400.0f));
    CHECK_FALSE(canvasUnderCursor({}, 150.0f, 80.0f));
}

TEST_CASE("a canvas holds its left and top edges and not its right and bottom ones", "[imgui][cursor]")
{
    const std::array canvases{ ScreenRect{ .left = 0.0f, .top = 0.0f, .width = 100.0f, .height = 100.0f },
        ScreenRect{ .left = 100.0f, .top = 0.0f, .width = 100.0f, .height = 100.0f } };
    const auto onEdge = canvasUnderCursor(canvases, 100.0f, 0.0f);
    REQUIRE(onEdge);
    CHECK(onEdge->index == 1);
    CHECK_THAT(onEdge->x, WithinAbs(0.0f, 1e-4));
    CHECK_FALSE(canvasUnderCursor(canvases, 50.0f, 100.0f));
}

TEST_CASE("of canvases that overlap, the cursor is on the one drawn last", "[imgui][cursor]")
{
    const std::array canvases{ ScreenRect{ .left = 0.0f, .top = 0.0f, .width = 300.0f, .height = 300.0f },
        ScreenRect{ .left = 100.0f, .top = 100.0f, .width = 100.0f, .height = 100.0f } };
    const auto overlap = canvasUnderCursor(canvases, 150.0f, 150.0f);
    REQUIRE(overlap);
    CHECK(overlap->index == 1);
    CHECK_THAT(overlap->x, WithinAbs(50.0f, 1e-4));

    const auto under = canvasUnderCursor(canvases, 50.0f, 50.0f);
    REQUIRE(under);
    CHECK(under->index == 0);
}

TEST_CASE("a stick pushed past its dead zone moves the cursor its way, up for a push up", "[imgui][cursor]")
{
    constexpr ScreenRect screen{ .left = 0.0f, .top = 0.0f, .width = 1920.0f, .height = 1080.0f };
    constexpr ScreenPoint center{ .x = 960.0f, .y = 540.0f };

    // a full push right for a tenth of a second at 0.8 of the screen's height a second
    const auto right = cursorFromStick(center, 1.0f, 0.0f, 0.1f, screen, 0.8f);
    CHECK_THAT(right.x, WithinAbs(960.0f + 86.4f, 1e-3));
    CHECK_THAT(right.y, WithinAbs(540.0f, 1e-3));

    // a push up moves it up the screen
    const auto up = cursorFromStick(center, 0.0f, 1.0f, 0.1f, screen, 0.8f);
    CHECK_THAT(up.y, WithinAbs(540.0f - 86.4f, 1e-3));

    // a small push moves it slower than in proportion, so it places finely
    const auto half = cursorFromStick(center, 0.575f, 0.0f, 0.1f, screen, 0.8f);
    CHECK_THAT(half.x - center.x, WithinAbs(86.4f / 4.0f, 1e-3));

    // inside the dead zone, or a NaN, it stays
    CHECK_THAT(cursorFromStick(center, 0.1f, 0.1f, 0.1f, screen, 0.8f).x, WithinAbs(960.0f, 1e-3));
    CHECK_THAT(cursorFromStick(center, NAN, 0.0f, 0.1f, screen, 0.8f).x, WithinAbs(960.0f, 1e-3));
}

TEST_CASE("the cursor a stick moves stays on the screen", "[imgui][cursor]")
{
    constexpr ScreenRect screen{ .left = 0.0f, .top = 0.0f, .width = 1920.0f, .height = 1080.0f };
    const auto past = cursorFromStick({ .x = 1910.0f, .y = 5.0f }, 1.0f, 1.0f, 1.0f, screen, 0.8f);
    CHECK_THAT(past.x, WithinAbs(1920.0f, 1e-3));
    CHECK_THAT(past.y, WithinAbs(0.0f, 1e-3));
}

TEST_CASE("a stick pushed up or down scrolls, and one pushed more to a side does not", "[imgui][cursor]")
{
    // a full push up for a second at 30 lines a second: 6 of the wheel's steps of 5 lines
    CHECK_THAT(wheelFromStick(0.0f, 1.0f, 1.0f, 30.0f), WithinAbs(6.0f, 1e-4));
    CHECK_THAT(wheelFromStick(0.0f, -1.0f, 1.0f, 30.0f), WithinAbs(-6.0f, 1e-4));
    CHECK_THAT(wheelFromStick(0.9f, 0.5f, 1.0f, 30.0f), WithinAbs(0.0f, 1e-4));
    CHECK_THAT(wheelFromStick(0.0f, 0.1f, 1.0f, 30.0f), WithinAbs(0.0f, 1e-4));
}
