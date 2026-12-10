#include <algorithm>
#include <cmath>
#include <numbers>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "vr/imgui/PanelResizeLogic.h"

using Catch::Matchers::WithinAbs;
using f4cf::imgui::internal::cornerResizeShift;
using f4cf::imgui::internal::dragCorner;
using f4cf::imgui::internal::PanelShift;
using f4cf::imgui::internal::PanelSize;

namespace
{
    struct Point
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    /**
     * A point of a panel along its top edge, at a length along the curve from its left edge, in its own frame: from
     * its middle, the curve's axis in front of it at -radius on y, as CurvedQuad bends it. A radius of 0 is flat.
     */
    Point alongTop(const PanelSize& size, const float radius, const float fromLeft)
    {
        if (radius <= 0.0f) {
            return { fromLeft - size.width * 0.5f, 0.0f, size.height * 0.5f };
        }
        const float used = (std::max)(radius, size.width / std::numbers::pi_v<float>);
        const float angle = (fromLeft - size.width * 0.5f) / used;
        return { used * std::sin(angle), used * std::cos(angle) - used, size.height * 0.5f };
    }

    /**
     * A point of the panel after the resize in the frame the panel had before it.
     */
    Point beforeFrame(const PanelShift& shift, const Point& point)
    {
        const float cos = std::cos(shift.turn);
        const float sin = std::sin(shift.turn);
        return { shift.x + point.x * cos - point.y * sin, shift.y + point.x * sin + point.y * cos, shift.z + point.z };
    }

    void checkPoint(const Point& point, const Point& expected)
    {
        CHECK_THAT(point.x, WithinAbs(expected.x, 1e-4));
        CHECK_THAT(point.y, WithinAbs(expected.y, 1e-4));
        CHECK_THAT(point.z, WithinAbs(expected.z, 1e-4));
    }
}

TEST_CASE("a corner drag grows the panel by the pointer's move", "[imgui][panelResize]")
{
    const PanelSize start{ 1440.0f, 768.0f };
    const PanelSize minSize{ 768.0f, 480.0f };
    const PanelSize maxSize{ 4096.0f, 4096.0f };
    const PanelSize grown = dragCorner(start, 96.0f, -48.0f, minSize, maxSize);
    CHECK_THAT(grown.width, WithinAbs(1536.0f, 1e-4));
    CHECK_THAT(grown.height, WithinAbs(720.0f, 1e-4));
}

TEST_CASE("a corner drag stops at the panel's least and most size", "[imgui][panelResize]")
{
    const PanelSize start{ 1440.0f, 768.0f };
    const PanelSize minSize{ 768.0f, 480.0f };
    const PanelSize maxSize{ 4096.0f, 4096.0f };
    const PanelSize small = dragCorner(start, -2000.0f, -2000.0f, minSize, maxSize);
    CHECK_THAT(small.width, WithinAbs(768.0f, 1e-4));
    CHECK_THAT(small.height, WithinAbs(480.0f, 1e-4));
    const PanelSize large = dragCorner(start, 5000.0f, 5000.0f, minSize, maxSize);
    CHECK_THAT(large.width, WithinAbs(4096.0f, 1e-4));
    CHECK_THAT(large.height, WithinAbs(4096.0f, 1e-4));
}

TEST_CASE("a flat panel's middle moves half the resize, right and down", "[imgui][panelResize]")
{
    const PanelShift shift = cornerResizeShift({ 30.0f, 16.0f }, { 34.0f, 20.0f }, 0.0f);
    CHECK_THAT(shift.x, WithinAbs(2.0f, 1e-5));
    CHECK_THAT(shift.y, WithinAbs(0.0f, 1e-5));
    CHECK_THAT(shift.z, WithinAbs(-2.0f, 1e-5));
    CHECK_THAT(shift.turn, WithinAbs(0.0f, 1e-6));
}

TEST_CASE("a resized panel keeps its top left corner where it was", "[imgui][panelResize]")
{
    const float radius = GENERATE(0.0f, 26.7f, 12.0f);
    const PanelSize from{ 30.0f, 16.0f };
    const PanelSize to = GENERATE(PanelSize{ 40.0f, 22.0f }, PanelSize{ 18.0f, 10.0f });
    CAPTURE(radius, to.width, to.height);

    const PanelShift shift = cornerResizeShift(from, to, radius);
    checkPoint(beforeFrame(shift, alongTop(to, radius, 0.0f)), alongTop(from, radius, 0.0f));
    // a little way along the edge is the same place too, so the left edge faces as it did
    checkPoint(beforeFrame(shift, alongTop(to, radius, 0.05f)), alongTop(from, radius, 0.05f));
}

TEST_CASE("a curved panel grown wider turns its middle along the curve", "[imgui][panelResize]")
{
    const PanelShift shift = cornerResizeShift({ 30.0f, 16.0f }, { 40.0f, 16.0f }, 26.7f);
    // the middle comes toward the front, as the curve does to the right, and faces the axis from there
    CHECK(shift.x > 0.0f);
    CHECK(shift.y < 0.0f);
    CHECK_THAT(shift.turn, WithinAbs(-5.0f / 26.7f, 1e-5));
}
