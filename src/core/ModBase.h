#pragma once

#include <optional>

#include "core/config/ConfigBase.h"
#include "core/modsconfig/ConfigPreviews.h"

namespace f4cf
{
    /**
     * Register a callback to run at the end of every frame, right after the mod's onFrameUpdate.
     *
     * This exists so an optional subsystem can be pumped without ModBase naming any of its symbols:
     * with static-library semantics, a mod that never calls that subsystem's API never pulls its
     * object files, so it pays neither the code size nor the frame cost. The subsystem registers
     * itself the first time the mod uses it - the ImGui UI layer does so when the first panel is
     * constructed - which is also why callbacks are never removed.
     *
     * Safe to call from inside a callback (a subsystem installing lazily from its own pump); the one
     * registered that way runs in the same frame. GAME thread only, like the callbacks themselves.
     */
    void registerFrameEndCallback(void (*callback)());

    /**
     * The plugin's version data, which F4SE for 1.10.980 and later loads a plugin by, in place of F4SEPlugin_Query: its
     * name and version, through the Address Library with CommonLibF4VR's struct layouts, on 1.10.984. F4SE reads it
     * from the DLL mapped as data, so no code has run yet: the mod exports it constant-initialized, beside
     * F4SEPlugin_Query and F4SEPlugin_Load, as `extern "C" DLLEXPORT constinit auto F4SEPlugin_Version =
     * f4cf::pluginVersionData(Version::PROJECT, { Version::MAJOR, Version::MINOR, Version::PATCH });`.
     */
    constexpr F4SE::PluginVersionData pluginVersionData(const std::string_view name, const REL::Version version)
    {
        F4SE::PluginVersionData data{};
        data.PluginVersion(version);
        data.PluginName(name);
        data.UsesAddressLibrary(true);
        data.UsesSigScanning(false);
        data.IsLayoutDependent(true);
        data.CompatibleVersions({ F4SE::RUNTIME_1_10_984 });
        return data;
    }

    class ModBase
    {
    public:
        struct Settings
        {
            // the name used for logging and VRUI folder structure
            std::string name;
            // the name reported to F4SE system (generally should be the same as name)
            std::string f4seName;
            // the version reported to F4SE system
            std::string version;
            // the singleton config object used by the mod
            ConfigBase* config;
            // the name of the log file
            std::string logFileName = name;
            // size of memory allocation for trampolines
            int trampolineAllocationSize = 256;
            // if to set up hook to call onFrameUpdate on every game frame
            bool setupMainGameLoop = false;
            // setting game loop late means that this mod will be the first to have its onFrameUpdate called
            // important for mods like FRIK that update the player skeleton
            bool setupMainGameLoopLate = false;
            // build the overlay rendering (font atlas, D3D pipeline, Submit hook) before the game leaves
            // the main menu, rather than on the first draw, which otherwise stalls its frame for ~0.1s;
            // for mods that draw panels, activation-sphere icons or other f4cf::render overlays
            bool preloadRendering = false;
            // register this mod's devbench tool, named after the mod, when devbench is installed (see devbench/README.md);
            // costs two relaxed atomic loads per frame while devbench isn't installed; once it is, the tool is armed and
            // records perf and a state snapshot every frame
            bool devbenchTool = true;
            // register this mod as a client of Mods Config FO4 VR's native API, under the mod's name, when Mods Config FO4 VR is
            // installed (see modsconfig/README.md); its config spec is matched to it by that name
            bool modsConfigClient = true;
            // the least version of Mods Config FO4 VR's API the mod works with: an older Mods Config FO4 VR is not connected to.
            // With 1 it connects to any, and uses what a later version added after a check of the client's apiVersion()
            std::uint32_t modsConfigMinVersion = 1;

            Settings(const std::string_view& name, const std::string_view& version, ConfigBase* config);
            Settings(const std::string_view& name, const std::string_view& version, ConfigBase* config, int trampolineAllocationSize, bool setupMainGameLoop);
            Settings(const std::string_view& name, const std::string_view& version, ConfigBase* config, const std::string_view& logFileName, int trampolineAllocationSize,
                bool setupMainGameLoop);
            Settings(const std::string_view& name, const std::string_view& f4seName, const std::string_view& version, ConfigBase* config, const std::string_view& logFileName,
                int trampolineAllocationSize, bool setupMainGameLoop, bool setupMainGameLoopLate = false);
        };

        explicit ModBase(Settings settings);
        virtual ~ModBase() = default;

        const std::string& getName() const;
        ConfigBase* getConfig() const;

        bool onF4SEPluginQuery(const F4SE::QueryInterface* skse, F4SE::PluginInfo* info) const;
        bool onF4SEPluginLoad(const F4SE::LoadInterface* f4se);

        void onFrameUpdateSafe();

    private:
        void logPluginGameStart() const;
        static void onF4VRSEMessage(F4SE::MessagingInterface::Message* msg);
        static void connectToModsConfigFO4(const std::string& name, std::uint32_t minVersion);
        void setupModsConfigClient();
        void onGameLoadedInner();
        void onGameSessionLoadedInner();

    protected:
        // Run F4SE plugin load and initialize the plugin given the init handle.
        virtual void onModLoaded(const F4SE::LoadInterface* f4SE) = 0;

        // On game fully loaded initialize things that should be initialized only once.
        virtual void onGameLoaded() = 0;

        // Game session can be initialized multiple times as it is fired on new game and save loaded events.
        virtual void onGameSessionLoaded() = 0;

        // Runs on every game frame, main logic goes here.
        virtual void onFrameUpdate() = 0;

        // Dump game data if requested in the "aDumpDataOnce" names of the config.
        virtual void checkDebugDump() const;

        // Bulk-add game items to the player inventory if requested in the "aAddItemsOnce" requests of the config.
        virtual void checkDebugAddItems() const;

        Settings _settings;
        const F4SE::MessagingInterface* _messaging = nullptr;

    private:
        // Mods Config FO4 VR's live preview of the mod's config, while the mod is its client and has a config
        std::optional<modsconfig::ConfigPreviews> _configPreviews;
    };

    // The ONE global to rule them ALL
    inline ModBase* g_mod;
}
