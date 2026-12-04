#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include "core/imgui/FlatPlacement.h"

using namespace f4cf::imgui;

namespace
{
    // a layout 16 units of 48 pixels high
    constexpr float LAYOUT_HEIGHT = 16.0f * 48.0f;

    bool same(const float left, const float right)
    {
        return std::abs(left - right) < 0.0001f;
    }
}

TEST_CASE("FlatPlacement: the scale draws the layout's height at two thirds of the screen's, times the text size")
{
    CHECK(same(flatPanelScale(1080, 1.0f, LAYOUT_HEIGHT), 1080.0f * 0.667f / 768.0f));
    CHECK(same(flatPanelScale(2160, 1.5f, LAYOUT_HEIGHT), 2160.0f * 0.667f / 768.0f * 1.5f));
    CHECK(same(flatPanelScale(1080, 1.0f, 15.0f * 48.0f), 1080.0f * 0.667f / 720.0f));
    CHECK(same(flatPanelScale(0, 1.5f, LAYOUT_HEIGHT), 1.0f));
    CHECK(same(flatPanelScale(1080, 1.0f, 0.0f), 1.0f));
}

TEST_CASE("FlatPlacement: the window is its shares of the screen, around its center")
{
    const auto window = flatPanelWindow(1920, 1080, { .width = 0.5f, .height = 0.6f, .centerX = 0.25f, .centerY = 0.5f, .textSize = 1.0f }, LAYOUT_HEIGHT);
    CHECK(same(window.width, 960.0f));
    CHECK(same(window.height, 648.0f));
    CHECK(same(window.left, 480.0f - 480.0f));
    CHECK(same(window.top, 540.0f - 324.0f));
    CHECK(same(window.scale, flatPanelScale(1080, 1.0f, LAYOUT_HEIGHT)));
}

TEST_CASE("FlatPlacement: the default window is centered, and as high as the layout on 16:9")
{
    const auto window = flatPanelWindow(1920, 1080, {}, LAYOUT_HEIGHT);
    CHECK(same(window.left + window.width * 0.5f, 960.0f));
    CHECK(same(window.top + window.height * 0.5f, 540.0f));
    CHECK(std::abs(window.height / window.scale - LAYOUT_HEIGHT) < 1.0f);
}

TEST_CASE("FlatPlacement: the shares of a dragged window give it back, to three places")
{
    const auto shares = flatPanelShares(1920, 1080, 100.0f, 50.0f, 1000.0f, 700.0f);
    CHECK(same(shares.width, 0.521f));
    CHECK(same(shares.height, 0.648f));
    CHECK(same(shares.centerX, 0.313f));
    CHECK(same(shares.centerY, 0.370f));
    const auto window = flatPanelWindow(1920, 1080, shares, LAYOUT_HEIGHT);
    CHECK(std::abs(window.left - 100.0f) < 2.0f);
    CHECK(std::abs(window.top - 50.0f) < 2.0f);
    CHECK(std::abs(window.width - 1000.0f) < 2.0f);

    const auto none = flatPanelShares(0, 0, 100.0f, 50.0f, 1000.0f, 700.0f);
    CHECK(same(none.width, FlatPanelShares{}.width));
}

TEST_CASE("FlatPlacement: the badge is at the top right, its margin a share of the screen's height")
{
    const auto placement = flatBadgePlacement(1920, 1080, 300.0f, 1.5f);
    CHECK(same(placement.top, 1080.0f * 0.03f));
    CHECK(same(placement.left, 1920.0f - 1080.0f * 0.03f - 450.0f));
    CHECK(same(placement.scale, 1.5f));
}
