#include "core/GameRuntime.h"

#include "core/config/ConfigBase.h"
#include "core/devbench/DevBench.h"
#include "core/game/DebugDump.h"
#include "core/game/PlayerNodes.h"
#include "core/modsconfig/ModsConfigFO4Api.h"
#include "core/render/TextFont.h"
#include "vr/debug/DebugAdjuster.h"
#include "vr/debug/DebugDraw.h"
#include "vr/game/VRPlayerNodes.h"
#include "vr/game/WandMovement.h"
#include "vr/input/VRControllersHaptic.h"
#include "vr/input/VRControllersManager.h"
#include "vr/input/VRControllersSuppressor.h"
#include "vr/render/PrimitiveDrawRenderer.h"
#include "vr/render/SubmitHook.h"
#include "vr/vrui/UIDevLayout.h"
#include "vr/vrui/UIManager.h"

#include <shellapi.h>

// Fallout 4 VR's side of GameRuntime: the controllers, the VR UI and the in-world debug draw each frame.
namespace f4cf
{
    namespace
    {
        /**
         * Opens the VR UI dev layout's file with Windows' default handler for it, on the desktop. The file is
         * there only once the dev layout is on and a VR UI has been shown since, so a press before then says so.
         */
        mods_config::api::FunctionResult openDevLayoutFile()
        {
            const auto path = vrui::UIDevLayout::filePath();
            std::error_code error;
            if (!std::filesystem::exists(path, error)) {
                return { .done = false, .message = "The file is made once the dev layout is on, saved, and a VR UI is shown." };
            }
            const auto result = reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
            if (result <= 32) {
                logger::warn("Windows did not open the dev layout file '{}' (error {})", path.string(), result);
                return { .done = false, .message = "Windows did not open the file. The mod's log has its path." };
            }
            return { .done = true, .message = {} };
        }
    }

    /**
     * Fallout 4 VR from 1.2.72 on.
     */
    bool GameRuntime::supports(const REL::Version& runtime) const
    {
        return runtime >= F4SE::RUNTIME_LATEST_VR;
    }

    /**
     * Main::OnIdle's call of a small lock helper, once a frame on the main thread.
     */
    GameRuntime::FrameCall GameRuntime::frameCall() const
    {
        const auto& site = RE::VRHookSites::MainUpdateFrameTick;
        return { site.address(), site.callee() };
    }

    /**
     * The font atlas the overlays draw text from, built in the background when the mod asked for its rendering early: CPU
     * only, so it can start now and be done long before the main menu.
     */
    void GameRuntime::onPluginLoaded(const bool preloadRendering)
    {
        if (preloadRendering) {
            render::preloadTextFont();
        }
    }

    /**
     * The controller input's devbench action, and the overlay's D3D resources when the mod asked for
     * them early: the game's device is up by the main menu.
     */
    void GameRuntime::onGameLoaded(const bool preloadRendering)
    {
        devbench::internal::addFrameworkAction({ "input",
            "the controller input suppressed or inverted now, so the game and other mods do not see it as it is: each owner (a "
            "part of this mod that suppresses input, as ImGuiPointer) with its buttons, axes and invertedAxes per physical hand, "
            "and the effective union of all of them, by the input binding grammar's names. Only this mod's own; another mod's "
            "tool has its",
            nlohmann::json::object(),
            [](const nlohmann::json&) {
                // game thread: only the game thread changes what is suppressed
                return input::suppressor().toJson();
            } });
        if (preloadRendering) {
            render::PrimitiveDrawRenderer::preload();
        }
    }

    /**
     * The controllers' state, suppressions and haptics start over: before a new game or a loaded save, and when the mod's
     * frame stops, so nothing it held stays suppressed or buzzing.
     */
    void GameRuntime::resetInput()
    {
        input::controllers().reset();
        input::suppressor().reset();
        input::haptics().reset();
    }

    /**
     * The game thread for the Submit hook's check, the controllers and the wands as of this frame, and the debug
     * draw's frame boundary, which is one atomic read until the mod first draws.
     */
    void GameRuntime::onFrameStart()
    {
        static bool s_gameThreadNoted = false;
        if (!s_gameThreadNoted) {
            s_gameThreadNoted = true;
            render::internal::noteGameThread();
        }

        const bool leftHanded = RE::VRSettings::IsLeftHandedMode();
        input::controllers().update(leftHanded);
        input::suppressor().update(leftHanded);
        input::haptics().update(leftHanded);
        game::WandMovement::onFrameStart();
        debug::DebugDraw::onFrameStart();
    }

    /**
     * The VR UI's frame update runs once in a frame, and from here it can run again.
     */
    void GameRuntime::beforeModUpdate()
    {
        vrui::uiManager().onFrameStart();
    }

    /**
     * The VR UI's frame update, which does nothing if the mod ran it at a point of its own, so a UI it attached is laid
     * out and drawn in this frame; then the debug adjuster's controller input on the config's debug field.
     */
    void GameRuntime::afterModUpdate(ConfigBase& config)
    {
        vrui::uiManager().onFrameUpdate();
        debug::DebugAdjuster::onFrameUpdate(config);
    }

    void GameRuntime::onFrameEnd()
    {
        debug::DebugDraw::onFrameEnd();
    }

    /**
     * The function `openDevLayoutFile` for a config spec's button.
     */
    void GameRuntime::addModsConfigFunctions(mods_config::api::ModsConfigFO4Client& client) const
    {
        client.addFunction("openDevLayoutFile", [](const mods_config::api::Params&) {
            return openDevLayoutFile();
        });
    }

    /**
     * The VR nodes in the "aDumpDataOnce" names: the Pip-Boy's, and the world from the scope camera up.
     */
    void GameRuntime::checkDebugDump(ConfigBase& config) const
    {
        if (config.checkDebugDumpDataOnceFor("pipboy")) {
            game::DebugDump::printNodes(game::getVRPlayerNodes()->pipboyRootNIFOnlyNode);
        }
        if (config.checkDebugDumpDataOnceFor("world")) {
            game::DebugDump::printNodes(game::getVRPlayerNodes()->primaryWeaponScopeCamera->parent->parent->parent->parent->parent->parent);
        }
    }
}
