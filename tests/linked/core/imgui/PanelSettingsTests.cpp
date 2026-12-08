#include <catch2/catch_test_macros.hpp>

#include <string>

#include "core/common/CommonUtils.h"
#include "core/imgui/PanelSurface.h"

using namespace f4cf;
using common::fEqual;
using imgui::PanelSettings;
using imgui::readPanelSettings;

namespace
{
    /**
     * A mod's defaults that are not the framework's, as a mod gives them.
     */
    PanelSettings modDefaults()
    {
        PanelSettings defaults;
        defaults.width = 30.0f;
        defaults.height = 16.0f;
        defaults.window.width = 0.6f;
        defaults.backBinding = { .hand = input::Hand::Primary, .type = input::ActivationType::Press, .button = vr::k_EButton_ApplicationMenu };
        defaults.walkAway = imgui::PanelWalkAway::Minimize;
        return defaults;
    }
}

TEST_CASE("PanelSettings: a missing key keeps the mod's default, and Back and the walk away are the mod's own")
{
    const auto defaults = modDefaults();
    const auto settings = readPanelSettings(toml::parse("[Panel]\nkBackBinding = { hand = \"any\", type = \"tap\", button = \"grip\" }\n"), defaults);
    CHECK(fEqual(settings.width, 30.0f));
    CHECK(fEqual(settings.height, 16.0f));
    CHECK(fEqual(settings.scale, defaults.scale));
    CHECK(fEqual(settings.window.width, 0.6f));
    CHECK(settings.moveBinding == defaults.moveBinding);
    CHECK(settings.recenterBinding == defaults.recenterBinding);
    // the key is the mod's to read, in the section it keeps it in
    CHECK(settings.backBinding == defaults.backBinding);
    CHECK(settings.walkAway == imgui::PanelWalkAway::Minimize);
}

TEST_CASE("PanelSettings: the [Panel] keys are read over the defaults")
{
    const std::string text = R"([Panel]
fScale = 4.5
fDistance = 120.0
fHeight = -20.0
fTilt = 10.0
fCurve = 2.0
fPanelWidth = 26.0
fPanelHeight = 14.0
kMoveBinding = { hand = "offhand", type = "hold", button = "trigger" }
fMoveSmoothing = 0.1
kRecenterBinding = { hand = "primary", type = "longpress", button = "grip" }
fRecenterDistance = 500.0
fScreenWidth = 0.5
fScreenHeight = 0.4
fScreenX = 0.3
fScreenY = 0.6
fTextSize = 1.2
)";
    const auto settings = readPanelSettings(toml::parse(text), modDefaults());
    CHECK(fEqual(settings.scale, 4.5f));
    CHECK(fEqual(settings.distance, 120.0f));
    CHECK(fEqual(settings.elevation, -20.0f));
    CHECK(fEqual(settings.tilt, 10.0f));
    CHECK(fEqual(settings.curve, 2.0f));
    CHECK(fEqual(settings.width, 26.0f));
    CHECK(fEqual(settings.height, 14.0f));
    CHECK(settings.moveBinding.hand == input::Hand::Offhand);
    CHECK(settings.moveBinding.button == vr::k_EButton_SteamVR_Trigger);
    CHECK(fEqual(settings.moveSmoothing, 0.1f));
    CHECK(settings.recenterBinding.hand == input::Hand::Primary);
    CHECK(settings.recenterBinding.button == vr::k_EButton_Grip);
    CHECK(fEqual(settings.recenterDistance, 500.0f));
    CHECK(fEqual(settings.window.width, 0.5f));
    CHECK(fEqual(settings.window.height, 0.4f));
    CHECK(fEqual(settings.window.centerX, 0.3f));
    CHECK(fEqual(settings.window.centerY, 0.6f));
    CHECK(fEqual(settings.window.textSize, 1.2f));
}

TEST_CASE("PanelSettings: a value out of its range is kept in it")
{
    const std::string text = R"([Panel]
fScale = 0.2
fDistance = 5.0
fCurve = -1.0
fPanelWidth = 4.0
fPanelHeight = 2.0
fScreenWidth = 1.5
fScreenHeight = 0.05
fScreenX = -0.5
fScreenY = 2.0
fTextSize = 3.0
)";
    const auto defaults = modDefaults();
    const auto settings = readPanelSettings(toml::parse(text), defaults);
    CHECK(fEqual(settings.scale, 1.0f));
    CHECK(fEqual(settings.distance, 20.0f));
    CHECK(fEqual(settings.curve, 0.0f));
    CHECK(fEqual(settings.width, defaults.minWidth));
    CHECK(fEqual(settings.height, defaults.minHeight));
    CHECK(fEqual(settings.window.width, 1.0f));
    CHECK(fEqual(settings.window.height, 0.2f));
    CHECK(fEqual(settings.window.centerX, 0.0f));
    CHECK(fEqual(settings.window.centerY, 1.0f));
    CHECK(fEqual(settings.window.textSize, 1.6f));
}
