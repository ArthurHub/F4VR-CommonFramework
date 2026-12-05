#include "ModBase.h"

#include <charconv>

#include <cpptrace/from_current.hpp>

#include "GameRuntime.h"
#include "MainLoopHook.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"
#include "core/devbench/DevBench.h"
#include "core/game/CoSave.h"
#include "core/game/DebugDump.h"
#include "core/game/DebugInventory.h"
#include "core/game/GameThread.h"
#include "core/modsconfig/ModsConfigFO4Api.h"
#include "core/perf/FrameSampler.h"
#include "core/perf/Perf.h"
#include "core/perf/Report.h"
#include "core/perf/Tracy.h"

#include "core/game/PlayerNodes.h"

namespace f4cf
{
    namespace
    {
        /**
         * Has the mod's texts follow the language of Mods Config FO4 VR's menu, where it gives one: none before the menu
         * loaded its own texts. A mod that has not loaded its texts yet loads them in it, and one that has loads them
         * again only when they are in another, so the game's language that is the menu's too is loaded once.
         */
        void followMenuLanguage()
        {
            const auto language = mods_config::api::ModsConfigFO4Client::get().language();
            auto& texts = common::Texts::get();
            if (!language.empty() && texts.setMenuLanguage(language) && texts.isLoaded() && texts.language() != language) {
                texts.reload();
            }
        }
    }

    /**
     * The one mod of the DLL, which ModBase::get() answers from here on: its name, the version reported to F4SE, its config and
     * how the framework runs it. An empty f4seName or logFileName is the mod's name.
     */
    ModBase::ModBase(const std::string_view name, const std::string_view version, ConfigBase* config, Settings settings)
        : _settings(std::move(settings)),
          _name(name),
          _version(version),
          _config(config)
    {
        if (_instance) {
            throw std::runtime_error("mod already initialized for " + _instance->_name);
        }
        if (_settings.f4seName.empty()) {
            _settings.f4seName = _name;
        }
        if (_settings.logFileName.empty()) {
            _settings.logFileName = _name;
        }
        _instance = this;
    }

    /**
     * The mod of the DLL, the subclass of ModBase its constructor made. Called before the mod is constructed, as from
     * another static's constructor, it has no mod to answer.
     */
    ModBase& ModBase::get()
    {
        return *_instance;
    }

    /**
     * The mod of the DLL, or null before its constructor ran and in a test without one: for the framework's code that
     * can run then.
     */
    ModBase* ModBase::tryGet()
    {
        return _instance;
    }

    const std::string& ModBase::getName() const
    {
        return _name;
    }

    const std::string& ModBase::getVersion() const
    {
        return _version;
    }

    ConfigBase* ModBase::getConfig() const
    {
        return _config;
    }

    namespace
    {
        /**
         * The license notice carried by every mod binary that links the framework, found with `strings` or a disassembler.
         * F4SE plugin load passes it to OutputDebugStringA: referenced code keeps it, where /OPT:REF would strip an unused constant.
         */
        constexpr auto LICENSE_NOTICE = "F4VR-CommonFramework " F4CF_VERSION " (statically linked) is licensed under GPL-3.0-or-later with a Modding Exception.";

        /**
         * The mod's version packed as F4SE packs a plugin's (REL::Version::pack), as F4SEPlugin_Version gives it, so
         * 1.10.0 and 11.0.0 stay apart. A part that isn't a number is 0, and parts past the fourth are left out.
         */
        std::uint32_t packedVersion(std::string_view version)
        {
            std::array<REL::Version::value_type, 4> parts{};
            for (auto& part : parts) {
                const auto dot = version.find('.');
                const auto text = version.substr(0, dot);
                std::from_chars(text.data(), text.data() + text.size(), part);
                if (dot == std::string_view::npos) {
                    break;
                }
                version.remove_prefix(dot + 1);
            }
            return REL::Version(parts).pack();
        }
    }

    /**
     * Run F4SE plugin query to check compatibility and fill out plugin info.
     */
    bool ModBase::onF4SEPluginQuery(const F4SE::QueryInterface* skse, F4SE::PluginInfo* info) const
    {
        bool success = false;
        CPPTRACE_TRY
        {
            logger::init(_settings.logFileName);
            logPluginGameStart();

            info->infoVersion = F4SE::PluginInfo::kVersion;
            info->name = _settings.f4seName.c_str();
            info->version = packedVersion(_version);

            if (skse->IsEditor()) {
                logger::critical("Loaded in editor, marking as incompatible");
                // ReSharper disable once CppUnreachableCode
            } else if (!GameRuntime::get().supports(skse->RuntimeVersion())) {
                logger::critical("Unsupported runtime version {}", skse->RuntimeVersion().string());
            } else {
                logger::info("F4SE Plugin Query v{} compatible: {} v{}", skse->F4SEVersion().string(), info->name, info->version);
                success = true;
            }
        }
        CPPTRACE_CATCH(const std::exception& ex)
        {
            const auto stacktrace = cpptrace::from_current_exception().to_string();
            logger::error("Unhandled exception: {}\n{}", ex.what(), stacktrace);
        }
        return success;
    }

    /**
     * Run F4SE plugin load and initialize the plugin given the init handle.
     * Handle any exceptions and log them.
     */
    bool ModBase::onF4SEPluginLoad(const F4SE::LoadInterface* f4se)
    {
        OutputDebugStringA(LICENSE_NOTICE);

        bool success = false;
        CPPTRACE_TRY
        {
            if (!logger::internal::_logger) {
                // F4SE for 1.10.980 and later read F4SEPlugin_Version and never called F4SEPlugin_Query
                logger::init(_settings.logFileName);
                logPluginGameStart();
            }
            if (!_config) {
                // every frame, load and save reads it; thrown, as CPPTRACE_TRY's block can't return: logged, and not loaded
                throw std::invalid_argument(std::format("'{}' was given no config: ModBase needs the mod's ConfigBase", _name));
            }
            logger::info("Init CommonLibF4 F4SE...");
            F4SE::Init(f4se, false);

            logger::info("Init config...");
            if (_settings.setupMainGameLoop) {
                // the frame applies a change of the file, so the config's members change only on the game thread
                _config->applyFileChangesOnFrame();
            }
            _config->load();

            // before any hook can open a zone; nothing unless the build links Tracy (F4CF_WITH_TRACY)
            perf::startTracy(_name.c_str());

            GameRuntime::get().onPluginLoaded(_settings.preloadRendering);

            logger::info("Register F4SE messages...");
            _messaging = F4SE::GetMessagingInterface();
            _messaging->RegisterListener(onF4SEMessageListener);
            if (_settings.coSaveId) {
                setupCoSave();
            }

            // the mod's hooks' and the framework's: the main loop, the overlays' player-space pass, the scene depth capture
            // and the console capture take a 14-byte jump each, a mod using them or not
            constexpr int FRAMEWORK_TRAMPOLINE_SIZE = 64;
            F4SE::AllocTrampoline(_settings.trampolineAllocationSize + FRAMEWORK_TRAMPOLINE_SIZE);

            // the frame runs the game-thread queue, so it takes tasks from here on, the mod's onModLoaded's too; a hook
            // installed late (setupMainGameLoopLate) runs those queued before it at its first frame
            game::GameThreadQueue::get().setAccepting(_settings.setupMainGameLoop);

            logger::info("Load Mod...");
            onModLoaded(f4se);

            if (_settings.setupMainGameLoop && !_settings.setupMainGameLoopLate && !main_hook::hook()) {
                game::GameThreadQueue::get().setAccepting(false);
            }

            logger::info("Load successful");
            success = true;
        }
        CPPTRACE_CATCH(const std::exception& ex)
        {
            const auto stacktrace = cpptrace::from_current_exception().to_string();
            logger::error("Unhandled exception: {}\n{}", ex.what(), stacktrace);
        }
        return success;
    }

    namespace
    {
        /**
         * Function-local static, not a namespace-level one: a subsystem's static initializer can run
         * before this translation unit's, and registering into a not-yet-constructed vector would be
         * undefined behaviour.
         */
        std::vector<void (*)()>& frameEndCallbacks()
        {
            static std::vector<void (*)()> callbacks;
            return callbacks;
        }
    }

    void registerFrameEndCallback(void (*callback)())
    {
        if (callback) {
            frameEndCallbacks().push_back(callback);
        }
    }

    /**
     * Runs on every game frame: the framework's frame work around the mod's onFrameUpdate. An exception is logged with
     * its stack trace and stops the mod's frame until the next session, so the game runs on without the mod rather than
     * crash; nothing is thrown into the game's frame.
     */
    void ModBase::onFrameUpdateSafe()
    {
        if (_frameStop != FrameStop::None) {
            return;
        }

        if constexpr (perf::TRACY_BUILT) {
            // one Tracy frame from each of the mod's updates to the next, like the frame interval
            perf::tracyFrameMark();
            // Tracy keeps "Main thread" for the thread that started it, the game thread when F4SE loads plugins there;
            // this names the game thread in case it is another
            static bool s_threadNamed = false;
            if (!s_threadNamed) {
                s_threadNamed = true;
                perf::tracyThreadName("game");
            }
        }

        // the mod's whole frame: perf readers count frames by it and call its thread the game thread
        const perf::Scope perfScope(perf::declareFrameSite(__FUNCTION__));
        // the frame interval and the compositor's timing, which perf reports each site against; one relaxed load while
        // recording is off
        perf::internal::sampleFrame();
        // declared out here: CPPTRACE_TRY runs its block in lambdas, and a site in there would be named after one
        static perf::Site frameEndCallbacksSite(__FUNCTION__, "frameEndCallbacks", __FILE__, __LINE__);
        static perf::Site gameThreadTasksSite(__FUNCTION__, "gameThreadTasks", __FILE__, __LINE__);

        CPPTRACE_TRY
        {
            // the game's input and the game-specific state of the frame, before anything reads them
            GameRuntime::get().onFrameStart();

            // the tasks handed to the game thread since the last frame, devbench's actions among them, so they read and
            // change state before the mod's update consumes it; a single relaxed load when nothing is queued
            if (auto& tasks = game::GameThreadQueue::get(); tasks.hasWork()) {
                const perf::Scope perfScope(gameThreadTasksSite);
                tasks.drain();
            }

            // the config was loaded again since the last frame, by the file watcher or with a session override, also one
            // a devbench action has just set: the config's subscribers are called here, on the game thread and before
            // the mod's update; one atomic exchange when it was not
            _config->notifySubscribersOfReload();

            GameRuntime::get().beforeModUpdate();

            onFrameUpdate();

            // after the mod's update, so what it changed is laid out and drawn in this frame
            GameRuntime::get().afterModUpdate(*_config);

            // this frame's devbench state snapshot, after every exit path of the mod's update; a single relaxed load
            // (two in a Tracy build) until the mod's devbench tool is armed
            devbench::internal::onFrameEnd();

            // Optional subsystems that self-registered (see registerFrameEndCallback); empty unless
            // the mod actually uses one, which is what keeps them out of binaries that do not.
            auto& callbacks = frameEndCallbacks();
            {
                const perf::Scope perfScope(frameEndCallbacksSite);
                for (std::size_t i = 0; i < callbacks.size(); ++i) {
                    callbacks[i]();
                }
            }

            GameRuntime::get().onFrameEnd();

            checkDebugDump();
            checkDebugAddItems();
        }
        CPPTRACE_CATCH(const std::exception& ex)
        {
            const auto stacktrace = cpptrace::from_current_exception().to_string();
            logger::critical("Error in onFrameUpdate: {}\n{}", ex.what(), stacktrace);
            stopFrame(FrameStop::Session, "onFrameUpdate");
        }
    }

    void ModBase::logPluginGameStart() const
    {
        const auto game = REL::Module::IsVR() ? "Fallout4VR" : "Fallout4";
        const auto runtimeVer = REL::Module::get().version();
        logger::info("Starting '{}' v{} ; {} v{} ; {} ; BaseAddress: 0x{:X}",
            _name,
            _version,
            game,
            runtimeVer.string(),
            common::toDateTimeString(std::chrono::system_clock::now(), "%Y-%m-%d %H:%M:%S%z"),
            REL::Module::get().base());
    }

    /**
     * Connects the mod's client of Mods Config FO4 VR under its name, which gives the menu what the mod added to it before,
     * while its API is of the least version the mod works with or later. Mods Config FO4 VR that is not installed is not
     * an error: the mod logs one line and works without it.
     */
    void ModBase::connectToModsConfigFO4(const std::string& name, const std::uint32_t minVersion)
    {
        using mods_config::api::ModsConfigFO4ApiV1;
        const int err = mods_config::api::ModsConfigFO4Client::get().connect(name, minVersion);
        if (err == 0) {
            logger::info("Connected to Mods Config FO4 (v{}, API v{}) as client '{}'", ModsConfigFO4ApiV1::inst->getModVersion(), ModsConfigFO4ApiV1::inst->getVersion(), name);
        } else if (err == 5) {
            logger::warn("Mods Config FO4 did not take the client '{}': its log says why", name);
        } else if (err == 4) {
            logger::warn("Mods Config FO4 is installed, but its API is older than version {}, which the mod needs: the mod has no client of its menu", minVersion);
        } else {
            logger::info("Mods Config FO4 is not available (error {}), so the mod has no client of its menu", err);
        }
    }

    /**
     * Gives the mod's client of Mods Config FO4 VR what the framework answers for every mod, and connects it: the states
     * `modVersion` and `configFile`, the config file the mod loaded, which a file of its config spec takes its path
     * from with `pathFromClientState`, the function `openDevLayoutFile` for a spec's button, the preview of a `live`
     * setting of that file through its overrides, and the mod's texts in the menu's language.
     */
    void ModBase::setupModsConfigClient()
    {
        auto& client = mods_config::api::ModsConfigFO4Client::get();
        client.addState("modVersion", [version = _version] {
            return std::optional<mods_config::api::Value>(version);
        });
        // the config's path is in the code page of Windows, and the API's texts are UTF-8
        client.addState("configFile", [config = _config] {
            const auto path = std::filesystem::path(config->getConfigFilePath()).u8string();
            return std::optional<mods_config::api::Value>(std::string(path.begin(), path.end()));
        });
        GameRuntime::get().addModsConfigFunctions(client);
        _configPreviews.emplace(*_config);
        _configPreviews->subscribe(client);
        // the menu tells its language as it loads its texts and as the player picks another
        client.subscribeToMenuEvents([](const mods_config::api::MenuEventType event, std::string_view) {
            if (event == mods_config::api::MenuEventType::LanguageChanged) {
                followMenuLanguage();
            }
        });
        connectToModsConfigFO4(_name, _settings.modsConfigMinVersion);
        followMenuLanguage();
    }

    /**
     * F4SE messages listener to handle post load, game loaded, new game, and save loaded events, then hand every
     * message to the mod's onF4SEMessage: the plugin's only listener for F4SE, as F4SE keeps one per plugin and sender.
     */
    // ReSharper disable once CppParameterMayBeConstPtrOrRef
    void ModBase::onF4SEMessageListener(F4SE::MessagingInterface::Message* msg)
    {
        if (!msg) {
            return;
        }

        if (msg->type == F4SE::MessagingInterface::kPostLoad && ModBase::get()._settings.modsConfigClient) {
            // every plugin's DLL is loaded by now, Mods Config FO4 VR's too
            ModBase::get().setupModsConfigClient();
        }

        if (msg->type == F4SE::MessagingInterface::kGameLoaded) {
            // One time event fired after all plugins are loaded and game is full in main menu
            logger::info("F4SE game loaded message...");
            ModBase::get().onGameLoadedInner();
        }

        if (msg->type == F4SE::MessagingInterface::kPreLoadGame || msg->type == F4SE::MessagingInterface::kNewGame) {
            // a save is about to load, or a new game to start: the old session, if any, ends
            logger::info("F4SE pre load game or new game message...");
            ModBase::get().onGameSessionUnloadingInner();
        }

        if (msg->type == F4SE::MessagingInterface::kPostLoadGame || msg->type == F4SE::MessagingInterface::kNewGame) {
            // If a game is loaded or a new game started re-initialize mod for clean slate
            logger::info("F4SE new game or save loaded message...");
            ModBase::get().onGameSessionLoadedInner();
        }

        CPPTRACE_TRY
        {
            ModBase::get().onF4SEMessage(*msg);
        }
        CPPTRACE_CATCH(const std::exception& ex)
        {
            logger::error("onF4SEMessage failed for message {}: {}\n{}", msg->type, ex.what(), cpptrace::from_current_exception().to_string());
        }
    }

    /**
     * The default for a mod that handles no F4SE message beyond the lifecycle hooks: nothing.
     */
    void ModBase::onF4SEMessage(const F4SE::MessagingInterface::Message&)
    {}

    /**
     * On game fully loaded initialize things that should be initialized only once.
     */
    void ModBase::onGameLoadedInner()
    {
        CPPTRACE_TRY
        {
            GameRuntime::get().onGameLoaded(_settings.preloadRendering);

            if (_settings.setupMainGameLoop && _settings.setupMainGameLoopLate && !main_hook::hook()) {
                game::GameThreadQueue::get().setAccepting(false);
            }

            onGameLoaded();
        }
        CPPTRACE_CATCH(const std::exception& ex)
        {
            const auto stacktrace = cpptrace::from_current_exception().to_string();
            logger::critical("Error in onGameLoaded: {}\n{}", ex.what(), stacktrace);
            stopFrame(FrameStop::Game, "onGameLoaded");
        }

        // after the mod's onGameLoaded, so the actions it adds there are in the tool's first descriptor; registered also
        // when it threw, so health says why the mod stopped
        if (_settings.devbenchTool) {
            try {
                devbench::internal::registerTool({ _name, _version, _config, _settings.setupMainGameLoop });
            } catch (const std::exception& ex) {
                logger::error("devbench tool not registered: {}", ex.what());
            }
        }
    }

    /**
     * Before each new session, a save's load or a new game: the controllers' input starts over, and the mod drops what
     * points into the old session's world. A mod stopped since its onGameLoaded threw is not called.
     */
    void ModBase::onGameSessionUnloadingInner()
    {
        GameRuntime::get().resetInput();
        if (_frameStop == FrameStop::Game) {
            return;
        }
        // the new session starts here, before a save's co-save is read, so a stop from that read lasts the session
        if (_frameStop == FrameStop::Session) {
            logger::info("The mod's frame runs again in the new session");
            _frameStop = FrameStop::None;
            game::GameThreadQueue::get().setAccepting(_settings.setupMainGameLoop);
            devbench::internal::setFrameStopped({});
        }

        CPPTRACE_TRY
        {
            onGameSessionUnloading();
        }
        CPPTRACE_CATCH(const std::exception& ex)
        {
            const auto stacktrace = cpptrace::from_current_exception().to_string();
            logger::critical("Error in onGameSessionUnloading: {}\n{}", ex.what(), stacktrace);
            stopFrame(FrameStop::Session, "onGameSessionUnloading");
        }
    }

    /**
     * Register the mod's co-save with F4SE under Settings::coSaveId, so its save and load reach onCoSaveWrite and
     * onCoSaveRead. F4SE's load interface, at plugin load.
     */
    void ModBase::setupCoSave() const
    {
        const auto serialization = F4SE::GetSerializationInterface();
        if (!serialization) {
            logger::error("F4SE has no serialization interface: the mod keeps nothing in the co-save");
            return;
        }
        serialization->SetUniqueID(_settings.coSaveId);
        serialization->SetSaveCallback(onF4SECoSaveWrite);
        serialization->SetLoadCallback(onF4SECoSaveRead);
        logger::info("Co-save registered as {:08X}", _settings.coSaveId);
    }

    /**
     * F4SE's save callback, inside the game's save: the mod writes its records. Skipped for a mod that never started.
     */
    void F4SEAPI ModBase::onF4SECoSaveWrite(const F4SE::SerializationInterface* serialization)
    {
        auto& mod = get();
        if (!serialization || mod._frameStop == FrameStop::Game) {
            return;
        }
        CPPTRACE_TRY
        {
            mod.onCoSaveWrite(game::CoSaveWriter(*serialization));
        }
        CPPTRACE_CATCH(const std::exception& ex)
        {
            const auto stacktrace = cpptrace::from_current_exception().to_string();
            logger::critical("Error in onCoSaveWrite: {}\n{}", ex.what(), stacktrace);
            mod.stopFrame(FrameStop::Session, "onCoSaveWrite");
        }
    }

    /**
     * F4SE's load callback, inside a save's load and only for a save with the mod's records: the mod reads them.
     */
    void F4SEAPI ModBase::onF4SECoSaveRead(const F4SE::SerializationInterface* serialization)
    {
        auto& mod = get();
        if (!serialization || mod._frameStop == FrameStop::Game) {
            return;
        }
        CPPTRACE_TRY
        {
            mod.onCoSaveRead(game::CoSaveReader(*serialization));
        }
        CPPTRACE_CATCH(const std::exception& ex)
        {
            const auto stacktrace = cpptrace::from_current_exception().to_string();
            logger::critical("Error in onCoSaveRead: {}\n{}", ex.what(), stacktrace);
            mod.stopFrame(FrameStop::Session, "onCoSaveRead");
        }
    }

    /**
     * Stop the mod's frame after the mod threw, for the session or for the rest of the game, and let go of the input it
     * held, so a button it suppressed reaches the game again. The game runs on without the mod.
     */
    void ModBase::stopFrame(const FrameStop stop, const std::string_view where)
    {
        if (_frameStop == FrameStop::Game) {
            return;
        }
        _frameStop = stop;
        GameRuntime::get().resetInput();
        // the tasks waiting would wait for a frame that may not come in this session
        game::GameThreadQueue::get().setAccepting(false);
        const auto reason =
            std::format("{} threw: the mod's frame is stopped {}", where, stop == FrameStop::Game ? "for the rest of the game" : "until the next save load or new game");
        logger::critical("{}", reason);
        devbench::internal::setFrameStopped(reason);
    }

    /**
     * Game session can be initialized multiple times as it is fired on new game and save loaded events.
     * We should clear and reload as much of the game state as we can.
     */
    void ModBase::onGameSessionLoadedInner()
    {
        if (_frameStop != FrameStop::None) {
            return;
        }

        CPPTRACE_TRY
        {
            if (_settings.setupMainGameLoop) {
                main_hook::checkFrameRan();
            }

            logger::info("Reload config...");
            _config->load();

            onGameSessionLoaded();

            // after the mod's own handling, so a client waiting on it finds the mod reset for the new session
            devbench::emit("sessionLoaded");
        }
        CPPTRACE_CATCH(const std::exception& ex)
        {
            const auto stacktrace = cpptrace::from_current_exception().to_string();
            logger::critical("Error in onGameSessionLoaded: {}\n{}", ex.what(), stacktrace);
            stopFrame(FrameStop::Session, "onGameSessionLoaded");
        }
    }

    namespace
    {
        /**
         * The perf table of every site since the last reset, one log line per row.
         */
        void logPerfReport()
        {
            if (!perf::isEnabled()) {
                logger::info("perf: recording is off; add 'perf_reset' to aDumpDataOnce to start a window, then 'perf' to log it");
                return;
            }
            const auto text = perf::formatReport(perf::readReport());
            std::string_view rest = text;
            while (!rest.empty()) {
                const auto end = rest.find('\n');
                logger::infoRaw("{}", rest.substr(0, end));
                rest = end == std::string_view::npos ? std::string_view() : rest.substr(end + 1);
            }
        }
    }

    /**
     * Dump game data if requested in the "aDumpDataOnce" names of the config.
     */
    void ModBase::checkDebugDump() const
    {
        // perf_reset is checked first since names match by substring, so "perf" would also match inside it
        const bool perfReset = _config->checkDebugDumpDataOnceFor("perf_reset");
        const bool perfDump = _config->checkDebugDumpDataOnceFor("perf");
        if (perfReset && !devbench::isArmed()) {
            // recording is off until the devbench tool is armed, and arming it starts the window
            devbench::internal::arm();
            logger::info("perf: recording from a new window; add 'perf' to aDumpDataOnce to log it");
        } else if (perfDump || perfReset) {
            // perf_reset logs the window it ends, so listing both logs it once
            logPerfReport();
            if (perfReset) {
                perf::reset();
            }
        }

        if (_config->checkDebugDumpDataOnceFor("all_nodes")) {
            game::DebugDump::printAllNodes();
        }
        GameRuntime::get().checkDebugDump(*_config);
        if (_config->checkDebugDumpDataOnceFor("fp_skelly")) {
            game::DebugDump::printNodes(game::getFirstPersonSkeleton());
        }
        if (_config->checkDebugDumpDataOnceFor("skelly")) {
            game::DebugDump::printNodes(game::getRootNode()->parent);
        }
        if (_config->checkDebugDumpDataOnceFor("geometry")) {
            game::DebugDump::dumpPlayerGeometry();
        }
    }

    /**
     * Bulk-add game items to the player inventory if requested in the "aAddItemsOnce" requests of the config.
     * The requests are consumed (cleared in memory + file) when read, so each runs exactly once.
     */
    void ModBase::checkDebugAddItems() const
    {
        const auto requests = _config->consumeDebugAddItemsOnce();
        if (!requests.empty()) {
            game::DebugInventory::iterateObjects(requests);
        }
    }
}
