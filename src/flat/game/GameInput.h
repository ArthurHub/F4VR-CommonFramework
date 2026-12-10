#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <span>
#include <utility>
#include <vector>

#include "core/input/KeyCombo.h"

namespace f4cf::game
{
    /**
     * Flat: the keys, mouse buttons and gamepad buttons pressed in the game's input queue, read before anything stops them,
     * so a mod's key is seen while an ImGui canvas takes the input as well. Codes are F4SE's: a key's virtual-key code
     * (0x79 F10, 0x1B Escape), a mouse button 256 and up, the wheel 264 up and 265 down, and a gamepad button 266 and up
     * (`GAMEPAD_BUTTON_OFFSET`), in F4SE's order: the D-pad's up, down, left and right, Start, Back, the left and right
     * sticks' presses, LB, RB, A, B, X, Y, LT and RT (281). `isHeld` is whether one is down now, for a chord. A stick's
     * push is not a button: `thumbstick` is where each stick is pushed now.
     *
     *     if (game::GameInput::get().wasPressed(0x79)) { toggleMenu(); }
     *     const auto& input = game::GameInput::get();
     *     if (input.wasPressed(GameInput::GAMEPAD_A) && input.isHeld(GameInput::GAMEPAD_LB)) { openWheel(); }
     *     for (const auto& press : game::GameInput::get().pressedKeys()) { bindKey(press.keyCode, press.modifiers); }
     *     if (game::GameInput::get().wasPressed(g_config.openKey)) { togglePanel(); }   // an input::KeyCombo, "Ctrl+45"
     */
    class GameInput
    {
    public:
        static GameInput& get()
        {
            static GameInput instance;
            return instance;
        }

        // a mouse button's code is this plus its number: 0 left, 1 right, 2 middle
        static constexpr std::uint32_t MOUSE_BUTTON_OFFSET = 256;
        static constexpr std::uint32_t WHEEL_UP = 264;
        static constexpr std::uint32_t WHEEL_DOWN = 265;

        // a gamepad button's code is this plus its place in F4SE's order: 0 the D-pad's up, 10 A, 15 RT
        static constexpr std::uint32_t GAMEPAD_BUTTON_OFFSET = 266;
        static constexpr std::uint32_t GAMEPAD_BUTTONS = 16;
        static constexpr std::uint32_t GAMEPAD_LB = 274;
        static constexpr std::uint32_t GAMEPAD_A = 276;
        static constexpr std::uint32_t GAMEPAD_B = 277;
        static constexpr std::uint32_t GAMEPAD_X = 278;
        static constexpr std::uint32_t GAMEPAD_Y = 279;
        static constexpr std::uint32_t GAMEPAD_RT = 281;

        // the keys held with a press, as bits of `KeyPress::modifiers`: MCM's bits of a hotkey's modifiers, input::KeyCombo's
        static constexpr std::uint32_t MODIFIER_SHIFT = input::MODIFIER_SHIFT;
        static constexpr std::uint32_t MODIFIER_CONTROL = input::MODIFIER_CONTROL;
        static constexpr std::uint32_t MODIFIER_ALT = input::MODIFIER_ALT;

        /**
         * A key or mouse button that went down: its F4SE code, and the Shift, Ctrl and Alt held as it did.
         */
        struct KeyPress
        {
            std::uint32_t keyCode = 0;
            std::uint32_t modifiers = 0;
        };

        /**
         * Where a gamepad's stick is pushed, each axis from -1 to 1: right and up are positive.
         */
        struct StickPush
        {
            float x = 0.0f;
            float y = 0.0f;
        };

        bool wasPressed(std::uint32_t keyCode) const;
        bool wasPressed(const input::KeyCombo& combo) const;
        bool isHeld(std::uint32_t keyCode) const;
        std::vector<KeyPress> pressedKeys() const;
        StickPush thumbstick(bool left) const;

        // Internal: a button going down or up in the queue, with the modifiers held as it went down.
        struct ButtonEdge
        {
            std::uint32_t keyCode = 0;
            bool down = false;
            std::uint32_t modifiers = 0;
        };

        // Internal: GameRuntime and the ImGui input source call these, on the game thread.
        void install();
        void onFrameStart();
        void setStopping(bool stopping);

        std::span<const ButtonEdge> edges() const
        {
            return _frameEdges;
        }

    private:
        GameInput() = default;

        using PerformInputProcessing_t = void (*)(RE::BSInputEventReceiver*, const RE::InputEvent*);

        // the receivers whose queue is read: MenuControls, PlayerControls and PlayerCamera
        static constexpr std::size_t RECEIVERS = 3;

        template <std::size_t Index>
        static void performInputProcessing(RE::BSInputEventReceiver* receiver, const RE::InputEvent* queueHead);

        static bool hookReceiver(const char* name, RE::BSInputEventReceiver* receiver, std::size_t index, PerformInputProcessing_t hook);
        void read(const RE::InputEvent* queueHead);
        bool stop(const RE::InputEvent& event, bool stopping);

        // the receivers' processing before ours: the game's, or another framework mod's that was put there first
        static inline std::atomic<PerformInputProcessing_t> s_originals[RECEIVERS]{};

        bool _installed = false;
        std::atomic<bool> _stopping{ false };

        // what the queue had since the frame began, and what it had in the frame before, which the frame reads
        mutable std::mutex _lock;
        std::vector<ButtonEdge> _pendingEdges;
        std::vector<ButtonEdge> _frameEdges;

        // the keys and buttons down in the queue now, by F4SE's code: pressed and not released since
        std::vector<std::uint32_t> _held;

        // the left and right sticks' last push in the queue: the game sends one as it changes
        std::array<StickPush, 2> _sticks{};

        // the events read last, by their address and time code, so each is read once: the receivers read the same queue,
        // and the game reuses an event's place for a later event, with its own time code
        std::vector<std::pair<const RE::InputEvent*, std::uint32_t>> _read;

        // the buttons pressed while the queue was stopped and not released since, by device and id: their release is
        // stopped too
        std::vector<std::pair<std::int32_t, std::int32_t>> _stoppedButtons;
    };
}
