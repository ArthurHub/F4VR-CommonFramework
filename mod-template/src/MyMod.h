#pragma once

#include "Config.h"
#include "core/ModBase.h"

namespace my_mod
{
    class MyMod : public ModBase
    {
    public:
        // 64 bytes of trampoline: the main loop, the overlays' player-space pass and the scene depth capture take 14 each
        MyMod()
            : ModBase(Version::PROJECT, Version::NAME, &g_config, { .trampolineAllocationSize = 64, .setupMainGameLoop = true })
        {}

    protected:
        virtual void onModLoaded(const F4SE::LoadInterface* f4SE) override;
        virtual void onGameLoaded() override;
        virtual void onGameSessionLoaded() override;
        virtual void onFrameUpdate() override;

    private:
        // the head gesture's zone; its owner key tags the buttons it takes from the game
        game::WandActivationSphere _headSphere{ "MyMod_HeadActivation" };

        // the head gesture's taps and holds this run, for the devbench tool's state
        std::uint32_t _headTaps = 0;
        std::uint32_t _headHolds = 0;
    };

    // The mod's one instance: constructing it makes it ModBase::get(), which the F4SE exports call
    inline MyMod g_myMod;
}
