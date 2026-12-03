#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "flat/imgui/CanvasWindowLogic.h"

using Catch::Matchers::WithinAbs;
using f4cf::imgui::internal::dragWindow;
using f4cf::imgui::internal::gripAt;
using f4cf::imgui::internal::keepWindowOnScreen;
using f4cf::imgui::internal::ScreenRect;
using f4cf::imgui::internal::WindowGesture;

namespace
{
    void checkRect(const ScreenRect& rect, const float left, const float top, const float width, const float height)
    {
        CHECK_THAT(rect.left, WithinAbs(left, 1e-4));
        CHECK_THAT(rect.top, WithinAbs(top, 1e-4));
        CHECK_THAT(rect.width, WithinAbs(width, 1e-4));
        CHECK_THAT(rect.height, WithinAbs(height, 1e-4));
    }
}

TEST_CASE("a window's grips are the squares of its bottom corners", "[imgui][window]")
{
    CHECK(gripAt(5.0f, 395.0f, 600.0f, 400.0f, 24.0f) == WindowGesture::ResizeLeft);
    CHECK(gripAt(590.0f, 380.0f, 600.0f, 400.0f, 24.0f) == WindowGesture::ResizeRight);
    CHECK(gripAt(300.0f, 395.0f, 600.0f, 400.0f, 24.0f) == WindowGesture::None);
    CHECK(gripAt(5.0f, 5.0f, 600.0f, 400.0f, 24.0f) == WindowGesture::None);
    CHECK(gripAt(5.0f, 375.0f, 600.0f, 400.0f, 24.0f) == WindowGesture::None);
    CHECK(gripAt(5.0f, 400.0f, 600.0f, 400.0f, 24.0f) == WindowGesture::None);
}

TEST_CASE("a moved window follows the cursor", "[imgui][window]")
{
    const ScreenRect start{ .left = 100.0f, .top = 50.0f, .width = 600.0f, .height = 400.0f };
    checkRect(dragWindow(start, WindowGesture::Move, 30.0f, -20.0f, 300.0f, 200.0f), 130.0f, 30.0f, 600.0f, 400.0f);
}

TEST_CASE("the right grip grows the window right and down", "[imgui][window]")
{
    const ScreenRect start{ .left = 100.0f, .top = 50.0f, .width = 600.0f, .height = 400.0f };
    checkRect(dragWindow(start, WindowGesture::ResizeRight, 50.0f, 40.0f, 300.0f, 200.0f), 100.0f, 50.0f, 650.0f, 440.0f);
    checkRect(dragWindow(start, WindowGesture::ResizeRight, -500.0f, -300.0f, 300.0f, 200.0f), 100.0f, 50.0f, 300.0f, 200.0f);
}

TEST_CASE("the left grip keeps the right edge in place", "[imgui][window]")
{
    const ScreenRect start{ .left = 100.0f, .top = 50.0f, .width = 600.0f, .height = 400.0f };
    checkRect(dragWindow(start, WindowGesture::ResizeLeft, -50.0f, 40.0f, 300.0f, 200.0f), 50.0f, 50.0f, 650.0f, 440.0f);
    // stopped at the least width, the right edge still at 700
    checkRect(dragWindow(start, WindowGesture::ResizeLeft, 500.0f, 0.0f, 300.0f, 200.0f), 400.0f, 50.0f, 300.0f, 400.0f);
}

TEST_CASE("a window is kept wholly on the screen", "[imgui][window]")
{
    checkRect(keepWindowOnScreen({ .left = -40.0f, .top = 900.0f, .width = 600.0f, .height = 400.0f }, 1920.0f, 1080.0f, 300.0f, 200.0f), 0.0f, 680.0f, 600.0f, 400.0f);
    checkRect(keepWindowOnScreen({ .left = 1500.0f, .top = -10.0f, .width = 600.0f, .height = 400.0f }, 1920.0f, 1080.0f, 300.0f, 200.0f), 1320.0f, 0.0f, 600.0f, 400.0f);
}

TEST_CASE("a window is at least its least size and at most the screen", "[imgui][window]")
{
    checkRect(keepWindowOnScreen({ .left = 100.0f, .top = 100.0f, .width = 100.0f, .height = 50.0f }, 1920.0f, 1080.0f, 300.0f, 200.0f), 100.0f, 100.0f, 300.0f, 200.0f);
    checkRect(keepWindowOnScreen({ .left = 100.0f, .top = 100.0f, .width = 3000.0f, .height = 2000.0f }, 1920.0f, 1080.0f, 300.0f, 200.0f), 0.0f, 0.0f, 1920.0f, 1080.0f);
    // a screen under the least size holds the window to the screen
    checkRect(keepWindowOnScreen({ .left = 0.0f, .top = 0.0f, .width = 100.0f, .height = 100.0f }, 250.0f, 150.0f, 300.0f, 200.0f), 0.0f, 0.0f, 250.0f, 150.0f);
}
