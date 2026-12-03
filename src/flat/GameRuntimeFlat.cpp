#include "core/GameRuntime.h"

#include "flat/game/GameInput.h"

// Flat Fallout 4's side of GameRuntime: its frame tick's place, and the game's input queue, read for a mod's keys and the
// ImGui canvases.
namespace f4cf
{
    /**
     * Flat Fallout 4 1.10.163, 1.10.984 and 1.11.240, the runtimes CommonLibF4VR's flat build has checked IDs for. Only
     * 1.10.163's F4SE asks: the later ones load the plugin by its version data.
     */
    bool GameRuntime::supports(const REL::Version& runtime) const
    {
        return runtime == F4SE::RUNTIME_1_10_163 || runtime == F4SE::RUNTIME_1_10_984 || runtime == F4SE::RUNTIME_1_11_240;
    }

    /**
     * Main::OnIdle's call of DemoteQueuedActors, VR's place in the frame. The hook checks the call before writing it.
     */
    GameRuntime::FrameCall GameRuntime::frameCall() const
    {
        const auto& site = RE::FlatHookSites::MainUpdateFrameTick;
        return { site.address(), site.callee() };
    }

    /**
     * Nothing to build ahead: the font atlas is for VR's overlays, and the ImGui canvases read the font file themselves.
     */
    void GameRuntime::onPluginLoaded(bool)
    {}

    /**
     * The game's input queue is read from now on.
     */
    void GameRuntime::onGameLoaded(bool)
    {
        game::GameInput::get().install();
    }

    void GameRuntime::resetInput()
    {}

    /**
     * The keys and mouse buttons the queue had since the frame before are the frame's.
     */
    void GameRuntime::onFrameStart()
    {
        game::GameInput::get().onFrameStart();
    }

    void GameRuntime::beforeModUpdate()
    {}

    void GameRuntime::afterModUpdate(ConfigBase&)
    {}

    void GameRuntime::onFrameEnd()
    {}

    void GameRuntime::addModsConfigFunctions(mods_config::api::ModsConfigFO4Client&) const
    {}

    void GameRuntime::checkDebugDump(ConfigBase&) const
    {}
}
