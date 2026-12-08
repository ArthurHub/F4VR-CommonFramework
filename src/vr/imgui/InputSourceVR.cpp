#include "core/imgui/InputSource.h"

#include <cmath>

#include "ImGuiKeyboard.h"
#include "ImGuiPointer.h"
#include "ImGuiThemeVR.h"
#include "PanelCornerResize.h"
#include "core/devbench/DevBench.h"
#include "core/game/GameUtils.h"
#include "core/imgui/ImGuiWindowKeys.h"
#include "core/imgui/controls/Controls.h"
#include "vr/input/VRControllersHaptic.h"
#include "vr/input/VRControllersManager.h"

// VR's side of the input source, built for VR only: the wand pointer, the thumbstick of the hand that points, and the VR
// keyboard. Flat's is InputSourceFlat.cpp.
namespace f4cf::imgui::internal
{
    namespace
    {
        // the class of the game's window, which WinMain registers and creates it with
        constexpr auto GAME_WINDOW_CLASS = "Fallout4VR";

        /**
         * Game thread: the framework's VR keyboard as it is now, after pressing the key asked for, if any: a key the page
         * does not have or that is dimmed, or a keyboard that is not shown, is an error and presses nothing.
         */
        nlohmann::json keyboardAction(const nlohmann::json& args)
        {
            if (const std::string key = devbench::argString(args, "key"); !key.empty()) {
                if (const auto pressed = keyboard().pressKey(key); !pressed) {
                    throw std::invalid_argument(pressed.error());
                }
            }
            const auto report = keyboard().report();
            nlohmann::json hands = nlohmann::json::object();
            for (const bool primaryHand : { true, false }) {
                const auto& hand = report.hands[primaryHand ? 0 : 1];
                hands[primaryHand ? "primary" : "offhand"] = { { "on", hand.on }, { "x", hand.x }, { "y", hand.y }, { "down", hand.down }, { "key", hand.key } };
            }
            nlohmann::json keys = nlohmann::json::array();
            for (const auto& key : report.keys) {
                keys.push_back({ { "label", key.label },
                    { "action", key.action },
                    { "x", key.x },
                    { "y", key.y },
                    { "width", key.width },
                    { "height", key.height },
                    { "enabled", key.enabled } });
            }
            return { { "open", report.open },
                { "page", report.page },
                { "shift", report.shift },
                { "caps", report.caps },
                { "text", report.text },
                { "cursor", report.cursor },
                { "width", report.width },
                { "height", report.height },
                { "hands", hands },
                { "keys", keys } };
        }
    }

    /**
     * Once the ImGui context is ready: the keys of the game's window, found by its class, and the keyboard's devbench
     * action.
     */
    void InputSource::install()
    {
        WindowKeys::get().install(FindWindowA(GAME_WINDOW_CLASS, nullptr));
        devbench::internal::addFrameworkAction({ "keyboard",
            "the framework's VR keyboard, shown while a text field of an ImGui canvas is edited: open, page (letters, symbols, "
            "accents, or numeric for a field that takes a number), shift, caps, the field's text and cursor as its line shows them, "
            "width and height of its canvas, each hand on it (on, x, y, down, the key it holds) and the keys of the page (label, "
            "action, x, y, width, height, enabled: false for a dimmed key), places in its canvas's pixels from its top left. With "
            "key, presses that key of the page first, as a pull on it does: by its label as shown, or its action (Backspace, Clear, "
            "Left, Right, Shift, Caps, Space, Enter, Done); a dimmed key is refused. ImGui gets what it types from the next frame, "
            "one stroke a frame",
            { { "key", devbench::argument("string", "keyboard: the key to press, by its label or action") } },
            &keyboardAction });
    }

    /**
     * Before each ImGui frame of the main context: the pointer first, then the keyboard, which reads the hands on it. While
     * a game menu takes the controllers' input the pointer is on none: the canvases are shown, and the game's menu has the
     * ray and the trigger. With no canvas shown, nothing is read from the game, and only a press that is still held is
     * waited out.
     */
    void InputSource::update(const std::vector<PointerTarget>& targets, const float deltaSeconds)
    {
        static const std::vector<PointerTarget> none;
        const auto& given = !targets.empty() && game::isGameMenuTakingInput() ? none : targets;
        // a physical keyboard's Escape gives an edited field back its text, as ImGui does
        WindowKeys::get().setTakingKeys(!given.empty(), true);
        pointer().update(given);
        keyboard().update(given, given.empty() ? 0.0f : deltaSeconds);
    }

    /**
     * Whether ImGui uses the mouse, as the main context's frame begins: the pointer hides the wand from the game then.
     */
    void InputSource::setWanted(const bool wantCaptureMouse)
    {
        pointer().setWanted(wantCaptureMouse);
    }

    /**
     * After the main context's frame: a press of the frame that asked for its pulse gets it, once, on the hand that points.
     */
    void InputSource::afterFrame()
    {
        if (const auto pattern = controls::get().pressPulse(); pattern && controls::get().pulsed()) {
            input::haptics().trigger(pointer().state().primaryHand ? input::Hand::Primary : input::Hand::Offhand, *pattern);
        }
    }

    void InputSource::onCanvasRemoved(const Canvas* canvas)
    {
        pointer().onCanvasRemoved(canvas);
        forgetCornerResize(canvas);
    }

    /**
     * Nothing: the window's keys are let go of by WindowKeys, and the trigger the pointer presses with is not the window's.
     */
    void InputSource::onFocusLost()
    {}

    /**
     * The keyboard in the theme's colors.
     */
    void InputSource::applyTheme(const Theme& theme)
    {
        keyboard().setStyle(keyboardStyle(theme, keyboard().style()));
    }

    /**
     * How far the thumbstick of the hand that points is pushed to a side. None while no hand points, as the thumbstick is
     * the game's then, and none for a push that is more up or down, which scrolls.
     */
    float InputSource::thumbstickSide() const
    {
        const auto& state = pointer().state();
        if (!state.canvas) {
            return 0.0f;
        }
        const auto push = input::controllers().getThumbstickValue(state.primaryHand ? input::Hand::Primary : input::Hand::Offhand);
        return std::abs(push.x) > std::abs(push.y) ? push.x : 0.0f;
    }

    /**
     * None: a game menu in VR leaves the panels in the world, where they are under it.
     */
    std::string InputSource::menuTakingInput() const
    {
        return {};
    }

    bool InputSource::menuKeepsInput(const std::string&) const
    {
        return false;
    }
}
