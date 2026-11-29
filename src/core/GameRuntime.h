#pragma once

namespace mods_config::api
{
    class ModsConfigFO4Client;
}

namespace f4cf
{
    class ConfigBase;

    /**
     * The game the build runs in, and what the framework does differently in it: Fallout 4 VR (GameRuntimeVR.cpp) or
     * flat Fallout 4 (GameRuntimeFlat.cpp), one of them per build (F4CF_RUNTIME). ModBase calls it at fixed points of the
     * plugin's lifecycle and of each frame, so its own code is the same for both.
     */
    class GameRuntime
    {
    public:
        static GameRuntime& get()
        {
            static GameRuntime instance;
            return instance;
        }

        // The call in the game's main loop that the frame hook redirects, and the function it calls; 0 in a runtime
        // without one.
        struct FrameCall
        {
            std::uintptr_t site = 0;
            std::uintptr_t callee = 0;
        };

        // Internal: ModBase calls these.

        bool supports(const REL::Version& runtime) const;
        FrameCall frameCall() const;
        void onPluginLoaded(bool preloadRendering);
        void onGameLoaded(bool preloadRendering);
        void resetInput();
        void onFrameStart();
        void beforeModUpdate();
        void afterModUpdate(ConfigBase& config);
        void onFrameEnd();
        void addModsConfigFunctions(mods_config::api::ModsConfigFO4Client& client) const;
        void checkDebugDump(ConfigBase& config) const;

    private:
        GameRuntime() = default;
    };
}
