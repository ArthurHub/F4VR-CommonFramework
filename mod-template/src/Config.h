#pragma once

#include "Resources.h"
#include "core/common/CommonUtils.h"
#include "core/config/ConfigBase.h"
#include "vr/game/WandActivationSphere.h"

namespace my_mod
{
    // one value for the DLL, however many files include this header
    inline const auto BASE_MOD_PATH = BASE_PATH + "\\" + std::string(Version::PROJECT);
    inline const auto CONFIG_PATH = BASE_MOD_PATH + "\\" + std::string(Version::PROJECT) + ".toml";

    /**
     * The mod's config: data/config/MyMod.toml, embedded as the default and reloaded live from the user's copy.
     */
    class Config : public ConfigBase
    {
    public:
        Config()
            : ConfigBase(Version::PROJECT, CONFIG_PATH, IDR_CONFIG)
        {}

        // the values, read in loadConfigInternal with the same defaults
        float myConfigValue = 3.0f;

        // the head gesture: the offhand at the face and its trigger, read from [MyMod_HeadActivation]
        game::WandActivationConfig headActivation;

    protected:
        virtual void loadConfigInternal(const toml::table& config) override;
    };

    inline Config g_config;
}
