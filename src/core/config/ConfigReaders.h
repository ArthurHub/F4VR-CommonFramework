#pragma once

#include <array>
#include <string>
#include <toml++/toml.hpp>
#include <vector>

namespace f4cf::input
{
    struct InputBinding;
    struct KeyCombo;
}

namespace f4cf::game
{
    struct WandActivationConfig;
}

namespace f4cf::render
{
    struct Color;
}

namespace f4cf::config
{
    /**
     * The readers of the config values that are more than one number or word, into the types the game code uses.
     * Each reads a loaded config, and returns the default it was given for a key that is missing or malformed.
     * ConfigBase derives from it, so a mod's config calls them by their names in its loadConfigInternal.
     */
    struct ConfigReaders
    {
        static RE::NiTransform getTransformValue(const toml::table& config, const char* section, const char* key, const RE::NiTransform& defaultValue);
        static std::array<float, 22> getHandPoseValue(const toml::table& config, const char* section, const char* key, const std::array<float, 22>& defaultValue);
        static input::InputBinding getInputBindingValue(const toml::table& config, const char* section, const char* key, const input::InputBinding& defaultValue);
        static input::KeyCombo getKeyComboValue(const toml::table& config, const char* section, const char* key, const input::KeyCombo& defaultValue);
        static render::Color getColorValue(const toml::table& config, const char* section, const char* key, const render::Color& defaultValue);
        static std::vector<std::string> getStringListValue(const toml::table& config, const char* section, const char* key, const std::vector<std::string>& defaultValue);
        static game::WandActivationConfig loadWandActivationConfig(const toml::table& config, const char* section, const game::WandActivationConfig& defaults);
    };
}
