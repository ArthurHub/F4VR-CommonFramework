#include "PanelSurface.h"

#include <algorithm>

#include "core/config/ConfigReaders.h"

namespace
{
    constexpr auto PANEL_SECTION = "Panel";
}

namespace f4cf::imgui
{
    /**
     * A panel's settings from the [Panel] keys of a mod's config over the mod's defaults: a key that is missing keeps
     * the default, and one out of its range is kept in it, so no panel is made too small or too near to use, or a window
     * off the screen. Back and what a walk away does are the mod's own, kept as the defaults have them.
     */
    PanelSettings readPanelSettings(const toml::table& config, const PanelSettings& defaults)
    {
        auto settings = defaults;
        const auto panel = config[PANEL_SECTION];
        const auto layoutSide = [](const float value, const float least, const float most) {
            return most > 0.0f ? std::clamp(value, least, (std::max)(least, most)) : (std::max)(value, least);
        };
        settings.width = layoutSide(panel["fPanelWidth"].value_or(defaults.width), defaults.minWidth, defaults.maxWidth);
        settings.height = layoutSide(panel["fPanelHeight"].value_or(defaults.height), defaults.minHeight, defaults.maxHeight);
        settings.scale = (std::max)(panel["fScale"].value_or(defaults.scale), 1.0f);
        settings.distance = (std::max)(panel["fDistance"].value_or(defaults.distance), 20.0f);
        settings.elevation = panel["fHeight"].value_or(defaults.elevation);
        settings.tilt = panel["fTilt"].value_or(defaults.tilt);
        settings.curve = (std::max)(panel["fCurve"].value_or(defaults.curve), 0.0f);
        settings.recenterDistance = panel["fRecenterDistance"].value_or(defaults.recenterDistance);
        settings.moveBinding = config::ConfigReaders::getInputBindingValue(config, PANEL_SECTION, "kMoveBinding", defaults.moveBinding);
        settings.moveSmoothing = panel["fMoveSmoothing"].value_or(defaults.moveSmoothing);
        settings.recenterBinding = config::ConfigReaders::getInputBindingValue(config, PANEL_SECTION, "kRecenterBinding", defaults.recenterBinding);
        settings.window.width = std::clamp(panel["fScreenWidth"].value_or(defaults.window.width), 0.2f, 1.0f);
        settings.window.height = std::clamp(panel["fScreenHeight"].value_or(defaults.window.height), 0.2f, 1.0f);
        settings.window.centerX = std::clamp(panel["fScreenX"].value_or(defaults.window.centerX), 0.0f, 1.0f);
        settings.window.centerY = std::clamp(panel["fScreenY"].value_or(defaults.window.centerY), 0.0f, 1.0f);
        settings.window.textSize = std::clamp(panel["fTextSize"].value_or(defaults.window.textSize), 0.6f, 1.6f);
        return settings;
    }

    /**
     * Writes a window's place and size on the flat screen to the [Panel] keys of a mod's config, at once, as a drag has
     * no Save: the text size is not a drag's.
     */
    void savePanelWindow(ConfigBase& config, const FlatPanelShares& shares)
    {
        config.saveConfigValues(PANEL_SECTION,
            { { "fScreenWidth", shares.width }, { "fScreenHeight", shares.height }, { "fScreenX", shares.centerX }, { "fScreenY", shares.centerY } });
    }
}
