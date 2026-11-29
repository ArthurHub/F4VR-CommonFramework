#include "MyMod.h"

#include "core/devbench/DevBench.h"
#include "core/game/GameUtils.h"
#include "core/game/PlayerNodes.h"
#include "vr/game/VRPlayerNodes.h"

// F4SE's entry points, which hand its calls to the mod: the framework sets up logging and the config, then calls onModLoaded
F4CF_PLUGIN_EXPORTS()

namespace
{
    /**
     * The mod's state in the devbench tool's `state` answer, copied each frame: plain values only, as a snapshot outlives
     * its frame.
     */
    struct MyModState
    {
        bool headInZone = false;
        std::uint32_t headTaps = 0;
        std::uint32_t headHolds = 0;
    };
}

namespace my_mod
{
    /**
     * F4SE load, before the game's data loads: register Papyrus functions and install hooks, and describe the mod to its
     * devbench tool.
     */
    void MyMod::onModLoaded(const F4SE::LoadInterface*)
    {
        // an agent picks the mod's tool by this line, so name the features someone would ask about
        devbench::setToolDescription("MyMod: TODO what the mod does - the head gesture");

        devbench::setStateProvider<MyModState>(
            "head: whether the offhand is in the head gesture's zone (read from the trigger it takes from the game), and its taps and holds",
            [this](MyModState& state) {
                const auto& head = g_config.headActivation;
                state.headInZone = _headSphere.isSuppressing(head.primary) || _headSphere.isSuppressing(head.secondary);
                state.headTaps = _headTaps;
                state.headHolds = _headHolds;
            },
            [](const MyModState& state) -> nlohmann::json {
                return { { "head", { { "inZone", state.headInZone }, { "taps", state.headTaps }, { "holds", state.headHolds } } } };
            });
    }

    /**
     * Once, when the game finishes loading: set up what lives for the whole run, such as the VR UI.
     */
    void MyMod::onGameLoaded()
    {
        //noop
    }

    /**
     * On a new game and on every save load: reset the state of the session before.
     */
    void MyMod::onGameSessionLoaded()
    {
        // the sphere's visual is of the session before; it is attached again on its next show
        _headSphere.detachVisual();
    }

    /**
     * Every frame, from the game's main loop.
     */
    void MyMod::onFrameUpdate()
    {
        // every frame, at the main menu and while a game loads too, where there is no player to read
        if (!game::isPlayerLoaded()) {
            return;
        }

        // the head gesture: reach the offhand to the face and tap or hold its trigger
        _headSphere.onFrameUpdate(game::getVRPlayerNodes()->hmdNode, g_config.headActivation, [this](const input::InputBinding& binding) {
            const bool held = binding == g_config.headActivation.secondary;
            ++(held ? _headHolds : _headTaps);
            game::showNotification(held ? "My Mod: head gesture held" : "My Mod: head gesture tapped");
            return true;
        });

        // TODO: add logic
    }
}
