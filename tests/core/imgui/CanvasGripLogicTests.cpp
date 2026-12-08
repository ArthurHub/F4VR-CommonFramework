#include <catch2/catch_test_macros.hpp>

#include "core/imgui/CanvasGripLogic.h"

using f4cf::imgui::internal::gripAt;
using f4cf::imgui::internal::WindowGesture;

TEST_CASE("a canvas's grips are the squares of its bottom corners", "[imgui][window]")
{
    CHECK(gripAt(5.0f, 395.0f, 600.0f, 400.0f, 24.0f) == WindowGesture::ResizeLeft);
    CHECK(gripAt(590.0f, 380.0f, 600.0f, 400.0f, 24.0f) == WindowGesture::ResizeRight);
    CHECK(gripAt(300.0f, 395.0f, 600.0f, 400.0f, 24.0f) == WindowGesture::None);
    CHECK(gripAt(5.0f, 5.0f, 600.0f, 400.0f, 24.0f) == WindowGesture::None);
    CHECK(gripAt(5.0f, 375.0f, 600.0f, 400.0f, 24.0f) == WindowGesture::None);
    CHECK(gripAt(5.0f, 400.0f, 600.0f, 400.0f, 24.0f) == WindowGesture::None);
}
