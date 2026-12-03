#pragma once

#include <optional>

#include "core/config/ConfigBase.h"
#include "core/modsconfig/ConfigPreviews.h"

namespace f4cf::game
{
    class CoSaveWriter;
    class CoSaveReader;
}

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
     * name and version, through the Address Library with CommonLibF4VR's struct layouts, on 1.10.984 and 1.11.x. F4SE
     * for 1.10.984 reads the 1.10.980 flags and F4SE for 1.11.x the 1.11.137 ones, so both are set, and any 1.11.x
     * build loads it, with the IDs of builds other than 1.11.240 unchecked. F4SE reads it from the DLL mapped as data,
     * so no code has run yet: the mod exports it constant-initialized, beside F4SEPlugin_Query and F4SEPlugin_Load, as
     * `extern "C" DLLEXPORT constinit auto F4SEPlugin_Version = f4cf::pluginVersionData(Version::PROJECT, { ... });`.
     */
    constexpr F4SE::PluginVersionData pluginVersionData(const std::string_view name, const REL::Version version)
    {
        F4SE::PluginVersionData data{};
        data.PluginVersion(version);
        data.PluginName(name);
        data.UsesAddressLibrary(true);
        data.UsesAddressLibraryAE(true);
        data.UsesSigScanning(false);
        data.IsLayoutDependent(true);
        data.IsLayoutDependentAE(true);
        data.CompatibleVersions({ F4SE::RUNTIME_1_10_984, F4SE::RUNTIME_1_11_240 });
        return data;
    }

    /**
     * The F4SE exports of a mod's DLL, which hand F4SE's calls to ModBase::get(): F4SEPlugin_Query, F4SEPlugin_Version,
     * which F4SE for flat Fallout 4 1.10.980 and later loads a plugin by in place of the query, and F4SEPlugin_Load.
     * Written once, at namespace scope in one .cpp of the mod that includes its Version.h, so a change of how F4SE loads
     * a plugin is the framework's alone.
     */
#define F4CF_PLUGIN_EXPORTS()                                                                                                                                           \
    extern "C" __declspec(dllexport) bool F4SEAPI F4SEPlugin_Query(const F4SE::QueryInterface* f4se, F4SE::PluginInfo* info)                                            \
    {                                                                                                                                                                   \
        return f4cf::ModBase::get().onF4SEPluginQuery(f4se, info);                                                                                                      \
    }                                                                                                                                                                   \
    extern "C" __declspec(dllexport) constinit auto F4SEPlugin_Version = f4cf::pluginVersionData(Version::PROJECT, { Version::MAJOR, Version::MINOR, Version::PATCH }); \
    extern "C" __declspec(dllexport) bool F4SEAPI F4SEPlugin_Load(const F4SE::LoadInterface* f4se)                                                                      \
    {                                                                                                                                                                   \
        return f4cf::ModBase::get().onF4SEPluginLoad(f4se);                                                                                                             \
    }

    class ModBase
    {
    public:
        /**
         * How the framework runs the mod, beside its name, version and config: given to the constructor with designated
         * initializers, in the fields' order (`{ .trampolineAllocationSize = 64, .setupMainGameLoop = true }`).
         */
        struct Settings
        {
            // the name reported to F4SE; empty is the mod's name
            std::string f4seName;
            // the log file's name; empty is the mod's name
            std::string logFileName;
            // bytes of trampoline for the mod's own hooks; the framework allocates its own hooks' beside it
            int trampolineAllocationSize = 256;
            // if to set up hook to call onFrameUpdate on every game frame
            bool setupMainGameLoop = false;
            // setting game loop late means that this mod will be the first to have its onFrameUpdate called
            // important for mods like FRIK that update the player skeleton
            bool setupMainGameLoopLate = false;
            // VR: build the overlay rendering (font atlas, D3D pipeline, Submit hook) before the game leaves
            // the main menu, rather than on the first draw, which otherwise stalls its frame for ~0.1s;
            // for mods that draw panels, activation-sphere icons or other f4cf::render overlays. Nothing on flat yet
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
            // the mod's ID in F4SE's co-save, four characters unique to the mod, as game::coSaveTag("MYMD"): its
            // onCoSaveWrite and onCoSaveRead keep per-save data there. 0 keeps nothing
            std::uint32_t coSaveId = 0;
        };

        ModBase(std::string_view name, std::string_view version, ConfigBase* config, Settings settings = {});
        virtual ~ModBase() = default;

        static ModBase& get();
        static ModBase* tryGet();

        const std::string& getName() const;
        const std::string& getVersion() const;
        ConfigBase* getConfig() const;

        bool onF4SEPluginQuery(const F4SE::QueryInterface* skse, F4SE::PluginInfo* info) const;
        bool onF4SEPluginLoad(const F4SE::LoadInterface* f4se);

        void onFrameUpdateSafe();

    private:
        void logPluginGameStart() const;
        static void onF4SEMessageListener(F4SE::MessagingInterface::Message* msg);
        static void connectToModsConfigFO4(const std::string& name, std::uint32_t minVersion);
        void setupModsConfigClient();
        void onGameLoadedInner();
        void onGameSessionUnloadingInner();
        void onGameSessionLoadedInner();
        void setupCoSave() const;
        static void F4SEAPI onF4SECoSaveWrite(const F4SE::SerializationInterface* serialization);
        static void F4SEAPI onF4SECoSaveRead(const F4SE::SerializationInterface* serialization);

        // how long the mod's frame stays stopped after the mod threw
        enum class FrameStop : std::uint8_t
        {
            // it runs
            None,
            // until the next save load or new game starts
            Session,
            // for the rest of the game, as the mod's onGameLoaded threw and the mod never started
            Game,
        };
        void stopFrame(FrameStop stop, std::string_view where);

    protected:
        // Run F4SE plugin load and initialize the plugin given the init handle.
        virtual void onModLoaded(const F4SE::LoadInterface* f4SE) = 0;

        // On game fully loaded initialize things that should be initialized only once.
        virtual void onGameLoaded() = 0;

        // Before each new session, a save's load or a new game, while the old session's world, if any, is still there:
        // drop what points into it. Not called on quitting to the main menu, which F4SE doesn't report.
        virtual void onGameSessionUnloading()
        {}

        // Game session can be initialized multiple times as it is fired on new game and save loaded events.
        virtual void onGameSessionLoaded() = 0;

        // Write the mod's per-save data as records of its co-save (Settings::coSaveId), inside the game's save.
        virtual void onCoSaveWrite(const game::CoSaveWriter& /*writer*/)
        {}

        // Read the records onCoSaveWrite wrote, inside a save's load: after onGameSessionUnloading reset the mod, before
        // onGameSessionLoaded. Not called for a save without them, as one made before the mod was installed.
        virtual void onCoSaveRead(const game::CoSaveReader& /*reader*/)
        {}

        // Runs on every game frame, main logic goes here.
        virtual void onFrameUpdate() = 0;

        // Every F4SE message, after the framework's own handling of it (the lifecycle hooks above). Does nothing unless overridden.
        virtual void onF4SEMessage(const F4SE::MessagingInterface::Message& msg);

        // Dump game data if requested in the "aDumpDataOnce" names of the config.
        virtual void checkDebugDump() const;

        // Bulk-add game items to the player inventory if requested in the "aAddItemsOnce" requests of the config.
        virtual void checkDebugAddItems() const;

        Settings _settings;
        const F4SE::MessagingInterface* _messaging = nullptr;

    private:
        // the mod of the DLL, which its constructor registers
        inline static ModBase* _instance = nullptr;

        // the mod's name (its log, its devbench tool, its Mods Config FO4 VR client and its folders), the version reported
        // to F4SE, and its config, one object for the mod's life
        std::string _name;
        std::string _version;
        ConfigBase* _config;

        // Mods Config FO4 VR's live preview of the mod's config, while the mod is its client and has a config
        std::optional<modsconfig::ConfigPreviews> _configPreviews;

        // whether the mod's frame is stopped since the mod threw; game thread only
        FrameStop _frameStop = FrameStop::None;
    };
}
