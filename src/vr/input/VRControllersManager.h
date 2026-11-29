#pragma once

#include <functional>
#include <optional>
#include <unordered_map>

#include "../../../external/openvr/openvr.h"
#include "AxisRepeat.h"
#include "core/input/InputBinding.h"

namespace f4cf::input
{
    enum VRButtonId : std::uint8_t
    {
        k_EButton_System = 0,
        k_EButton_ApplicationMenu = 1,
        k_EButton_Grip = 2,
        k_EButton_DPad_Left = 3,
        k_EButton_DPad_Up = 4,
        k_EButton_DPad_Right = 5,
        k_EButton_DPad_Down = 6,
        k_EButton_A = 7,

        k_EButton_ProximitySensor = 31,

        k_EButton_Axis0 = 32,
        k_EButton_Axis1 = 33,
        k_EButton_Axis2 = 34,
        k_EButton_Axis3 = 35,
        k_EButton_Axis4 = 36,

        // aliases for well known controllers
        k_EButton_SteamVR_Touchpad = k_EButton_Axis0,
        k_EButton_SteamVR_Trigger = k_EButton_Axis1,

        k_EButton_Dashboard_Back = k_EButton_Grip,

        k_EButton_Knuckles_A = k_EButton_Grip,
        k_EButton_Knuckles_B = k_EButton_ApplicationMenu,
        k_EButton_Knuckles_JoyStick = k_EButton_Axis3,

        k_EButton_Max = 64
    };

    inline uint64_t ButtonMaskFromId(const VRButtonId id)
    {
        return 1ull << id;
    }

    // TODO: remove this after migrating all code from getControllerState_DEPRECATED
    enum class TrackerType : std::uint8_t
    {
        HMD,
        Left,
        Right,
        Vive
    };

    /**
     * Manages VR controller input states and button interaction logic
     */
    class VRControllersManager
    {
    public:
        static VRControllersManager& get();

        /**
         * Adjusts a physical controller's freshly polled state before press/hold/tap tracking sees it.
         * Called on the main thread from update(), once per controller per frame.
         */
        using ControllerStateAdjuster = std::function<void(vr::ETrackedControllerRole role, vr::VRControllerState_t& state)>;

        void update(bool isLeftHanded);

        void setControllerStateAdjuster(ControllerStateAdjuster adjuster);

        void reset();

        void setDebounceCooldown(float seconds);

        vr::VRControllerState_t getControllerState_DEPRECATED(TrackerType a_tracker) const;

        bool check(const InputBinding& binding);
        bool check(const InputBinding& binding, Hand hand);

        bool isTouching(Hand hand, vr::EVRButtonId button) const;
        bool isTouching(Hand hand, int button) const;
        bool isTouching(vr::ETrackedControllerRole hand, vr::EVRButtonId button) const;

        bool isPressed(Hand hand, vr::EVRButtonId button);
        bool isPressed(Hand hand, int button);
        bool isPressed(vr::ETrackedControllerRole hand, vr::EVRButtonId button);

        bool isPressHeldDown(Hand hand, vr::EVRButtonId button, float minHoldDurationSeconds = 0) const;
        bool isPressHeldDown(Hand hand, int button, float minHoldDurationSeconds = 0) const;
        bool isPressHeldDown(vr::ETrackedControllerRole hand, vr::EVRButtonId button, float minHoldDurationSeconds = 0) const;

        bool isReleased(Hand hand, vr::EVRButtonId button, float maxHoldDurationSeconds = 99);
        bool isReleased(Hand hand, int button, float maxHoldDurationSeconds = 99);
        bool isTap(Hand hand, vr::EVRButtonId button);
        bool isTap(Hand hand, int button);
        bool isReleased(vr::ETrackedControllerRole hand, vr::EVRButtonId button, float maxHoldDurationSeconds = 99);

        bool isLongPressed(Hand hand, vr::EVRButtonId button, float durationSeconds = 0.6f, bool clear = true);
        bool isLongPressed(vr::ETrackedControllerRole hand, vr::EVRButtonId button, float durationSeconds = 0.6f, bool clear = true);

        bool isDoublePressed(Hand hand, vr::EVRButtonId button, float maxIntervalSeconds = 0.4f);
        bool isDoublePressed(Hand hand, int button, float maxIntervalSeconds = 0.4f);
        bool isDoublePressed(vr::ETrackedControllerRole hand, vr::EVRButtonId button, float maxIntervalSeconds = 0.4f);

        vr::VRControllerAxis_t getAxisValue(Hand primaryHand, Axis axis) const;
        vr::VRControllerAxis_t getAxisValue(vr::ETrackedControllerRole hand, Axis axis) const;
        bool isAxisPressed(Hand primaryHand, Axis axis, Direction direction, float threshold = 0.85f, float cooldown = 0.15f, bool accelerate = true);
        bool isAxisPressed(vr::ETrackedControllerRole hand, Axis axis, Direction direction, float threshold = 0.85f, float cooldown = 0.15f, bool accelerate = true);
        std::optional<Direction> getAxisPressedDirection(Hand primaryHand, Axis axis, float threshold = 0.85f, float cooldown = 0.15f, bool accelerate = true);
        std::optional<Direction> getAxisPressedDirection(vr::ETrackedControllerRole hand, Axis axis, float threshold = 0.85f, float cooldown = 0.15f, bool accelerate = true);

        vr::VRControllerAxis_t getThumbstickValue(Hand primaryHand) const;
        vr::VRControllerAxis_t getThumbstickValue(vr::ETrackedControllerRole hand) const;
        bool isThumbstickPressed(Hand primaryHand, Direction direction, float threshold = 0.85f, float cooldown = 0.15f, bool accelerate = true);
        bool isThumbstickPressed(vr::ETrackedControllerRole hand, Direction direction, float threshold = 0.85f, float cooldown = 0.15f, bool accelerate = true);
        std::optional<Direction> getThumbstickPressedDirection(Hand primaryHand, float threshold = 0.85f, float cooldown = 0.15f, bool accelerate = true);
        std::optional<Direction> getThumbstickPressedDirection(vr::ETrackedControllerRole hand, float threshold = 0.85f, float cooldown = 0.15f, bool accelerate = true);

        float getControllerHeading(Hand primaryHand) const;
        float getControllerHeading(vr::ETrackedControllerRole hand) const;
        float getControllerRelativeHeading(Hand primaryHand) const;
        float getControllerRelativeHeading(vr::ETrackedControllerRole hand) const;

        // Convenience forwarders to haptics() (see VRControllersHaptic.h); prefer haptics() directly
        // for the pattern library (HapticPattern) and playback control.
        static void triggerHaptic(Hand primaryHand, float durationSeconds = 0.1f, float intensity = 0.3f);
        static void triggerHaptic(vr::ETrackedControllerRole hand, float durationSeconds = 0.2f, float intensity = 0.3f);
        static float getHMDHeading();

    private:
        VRControllersManager() = default;

        // Internal state for one controller (left or right)
        struct ControllerState
        {
            vr::TrackedDeviceIndex_t index = vr::k_unTrackedDeviceIndexInvalid;
            vr::VRControllerState_t current{};
            vr::VRControllerState_t previous{};
            vr::TrackedDevicePose_t pose{};
            bool valid = false;
            std::unordered_map<vr::EVRButtonId, float> pressStartTimes; // Track how long each button has been held
            std::unordered_map<vr::EVRButtonId, float> pressStartTimesForRelease;
            std::unordered_map<vr::EVRButtonId, float> lastPressTime;
            std::unordered_map<vr::EVRButtonId, float> lastReleaseTime;
            std::unordered_map<vr::EVRButtonId, float> lastPressDownTime; // Track time of last press-down for double press detection
            std::unordered_map<vr::EVRButtonId, bool> longPressHandled; // Track if long press was handled
            AxisRepeat axisRepeat[vr::k_unControllerStateAxisCount];

            void update(vr::TrackedDeviceIndex_t newIndex, float now, vr::ETrackedControllerRole role, const ControllerStateAdjuster& adjuster);
            void reset();
            bool isPressed(vr::EVRButtonId button) const;
            bool isTouching(vr::EVRButtonId button) const;
            bool justPressed(vr::EVRButtonId button, float now, float debounceCooldown);
            bool justReleased(vr::EVRButtonId button, float now, float debounceCooldown);
            bool justDoublePressed(vr::EVRButtonId button, float now, float maxInterval);
            static bool checkDebounce(float& lastTime, float now, float cooldown);
            vr::VRControllerAxis_t getAxis(uint32_t axisIndex) const;
            std::optional<Direction> stepAxis(uint32_t axisIndex, Direction accepted, float now, float threshold, float cooldown, bool accelerate);
            float getHeldDuration(vr::EVRButtonId button, float now) const;
            void clearHeldDuration(vr::EVRButtonId button);
            float getHeldDurationForRelease(vr::EVRButtonId button, float now) const;
            float getHeading() const;
        };

        static float getCurrentTimeSeconds();
        const ControllerState& get(vr::ETrackedControllerRole hand) const;
        ControllerState& get(vr::ETrackedControllerRole hand);
        vr::ETrackedControllerRole getHand(Hand hand) const;

        ControllerState _left;
        ControllerState _right;
        bool _leftHanded = false;
        ControllerStateAdjuster _controllerStateAdjuster;
        float _currentTime = 0.0f;
        float _debounceCooldown = 0.1f; // default 100 ms
    };

    /**
     * The controllers' input, as VRControllersManager::get().
     */
    inline VRControllersManager& controllers()
    {
        return VRControllersManager::get();
    }
}
