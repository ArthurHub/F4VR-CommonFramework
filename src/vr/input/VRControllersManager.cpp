#include "VRControllersManager.h"

#include <cmath>
#include <numbers>

#include "VRControllersSuppressor.h"
#include "vr/input/VRControllersHaptic.h"

#include "../../../external/openvr/openvr.h"
#include "core/perf/Perf.h"

namespace f4cf::input
{
    namespace
    {
        /**
         * A button query on the controller of a hand, or on both for Hand::Any, which is true on either. Both are asked
         * every time, as a press or release query clears what it read on its controller.
         */
        template <class Query>
        bool onHand(const Hand hand, const vr::ETrackedControllerRole role, Query&& query)
        {
            if (hand != Hand::Any) {
                return query(role);
            }
            const bool left = query(vr::TrackedControllerRole_LeftHand);
            const bool right = query(vr::TrackedControllerRole_RightHand);
            return left || right;
        }
    }

    VRControllersManager& VRControllersManager::get()
    {
        static VRControllersManager instance;
        return instance;
    }

    /**
     * Update controller states; must be called each frame
     */
    void VRControllersManager::update(const bool isLeftHanded)
    {
        F4CF_PERF_FUNCTION();

        if (!vr::VRSystem()) {
            return;
        }

        _leftHanded = isLeftHanded;

        _left.index = vr::VRSystem()->GetTrackedDeviceIndexForControllerRole(vr::TrackedControllerRole_LeftHand);
        _right.index = vr::VRSystem()->GetTrackedDeviceIndexForControllerRole(vr::TrackedControllerRole_RightHand);

        const auto now = getCurrentTimeSeconds();

        _left.update(_left.index, now, vr::TrackedControllerRole_LeftHand, _controllerStateAdjuster);
        _right.update(_right.index, now, vr::TrackedControllerRole_RightHand, _controllerStateAdjuster);

        _currentTime = now;
    }

    /**
     * Set (or clear with an empty function) the adjuster applied to each controller's polled state before
     * press tracking. For when the state read through the shared IVRSystem vtable doesn't reflect the physical
     * hardware: another mod may rewrite it for every reader, which SelfControllerReadScope can't see past
     * (e.g. remapping the trigger between hands), and the adjuster can restore the physical values from that
     * mod's own API.
     */
    void VRControllersManager::setControllerStateAdjuster(ControllerStateAdjuster adjuster)
    {
        _controllerStateAdjuster = std::move(adjuster);
    }

    /**
     * Resets the controllers state to clear any tracked button presses, release, long presses, etc.
     * Useful when knowing the game is changing state that the global VR controllers manager is unaware of.
     * Examples:
     * - Closing of a message box
     * - Loading of a game
     */
    void VRControllersManager::reset()
    {
        _left.reset();
        _right.reset();
        _currentTime = getCurrentTimeSeconds();
    }

    /**
     * Sets the debounce cooldown time (in seconds) between consecutive presses
     */
    void VRControllersManager::setDebounceCooldown(const float seconds)
    {
        _debounceCooldown = seconds;
    }

    /**
     * Evaluate a config-loaded InputBinding against the current controller state.
     * Dispatches to the matching check method based on binding.type. If the binding has a modifier,
     * it must be held down (on its own hand, or the binding's hand if unspecified) for the binding to
     * trigger. A `duration` of 0 falls back to a sensible per-type default. A Disabled binding always
     * returns false. Returns true when the binding's activation condition is met.
     * A binding of any hand is checked on both hands, each with a modifier of no hand on its own, and a
     * modifier of any hand is held on either.
     */
    bool VRControllersManager::check(const InputBinding& binding)
    {
        if (binding.hand == Hand::Any) {
            // both, every frame: a long press clears itself, so the second hand is not skipped
            const bool primary = check(binding.on(Hand::Primary));
            const bool offhand = check(binding.on(Hand::Offhand));
            return primary || offhand;
        }

        if (binding.modifier) {
            const Hand modifierHand = binding.modifier->hand.value_or(binding.hand);
            if (!isPressHeldDown(modifierHand, binding.modifier->button)) {
                return false;
            }
        }

        switch (binding.type) {
        case ActivationType::Disabled:
            return false;
        case ActivationType::Touch:
            return isTouching(binding.hand, binding.button);
        case ActivationType::Press:
            return isPressed(binding.hand, binding.button);
        case ActivationType::HoldDown:
            return isPressHeldDown(binding.hand, binding.button, binding.duration);
        case ActivationType::Release:
            return isReleased(binding.hand, binding.button, binding.duration > 0.0f ? binding.duration : 99.0f);
        case ActivationType::Tap:
            return isTap(binding.hand, binding.button);
        case ActivationType::LongPress:
            return isLongPressed(binding.hand, binding.button, binding.duration > 0.0f ? binding.duration : 0.6f);
        case ActivationType::DoublePress:
            return isDoublePressed(binding.hand, binding.button, binding.duration > 0.0f ? binding.duration : 0.4f);
        case ActivationType::AxisDirection:
            return isAxisPressed(binding.hand, binding.axis, binding.direction, binding.threshold, binding.cooldown, binding.accelerate);
        default:
            return false;
        }
    }

    /**
     * Whether the binding fires on `hand`: a binding of any hand checked on it alone, and one of a hand that is
     * the same controller checked as it is. For an input of the hand that does something, as the hand that
     * points at a UI. False for a binding of the other controller.
     */
    bool VRControllersManager::check(const InputBinding& binding, const Hand hand)
    {
        if (binding.hand == Hand::Any) {
            return check(binding.on(hand));
        }
        return getHand(binding.hand) == getHand(hand) && check(binding);
    }

    /**
     * Returns true if the specified button is being touched on the given hand
     * Regular primary is right hand, but if left hand mode is on then primary is left hand.
     */
    bool VRControllersManager::isTouching(const Hand hand, const vr::EVRButtonId button) const
    {
        return onHand(hand, getHand(hand), [&](const vr::ETrackedControllerRole role) {
            return isTouching(role, button);
        });
    }

    bool VRControllersManager::isTouching(const Hand hand, const int button) const
    {
        return isTouching(hand, static_cast<vr::EVRButtonId>(button));
    }

    bool VRControllersManager::isTouching(const vr::ETrackedControllerRole hand, const vr::EVRButtonId button) const
    {
        return get(hand).isTouching(button);
    }

    /**
     * Returns true if the button was just pressed, factoring in debounce
     * Regular primary is right hand, but if left hand mode is on then primary is left hand.
     */
    bool VRControllersManager::isPressed(const Hand hand, const vr::EVRButtonId button)
    {
        return onHand(hand, getHand(hand), [&](const vr::ETrackedControllerRole role) {
            return isPressed(role, button);
        });
    }

    bool VRControllersManager::isPressed(const Hand hand, const int button)
    {
        return isPressed(hand, static_cast<vr::EVRButtonId>(button));
    }

    bool VRControllersManager::isPressed(const vr::ETrackedControllerRole hand, const vr::EVRButtonId button)
    {
        return get(hand).justPressed(button, _currentTime, _debounceCooldown);
    }

    /**
     * Returns true if the button is currently held down
     * This will return true for EVERY frame while the button is pressed.
     * Regular primary is right hand, but if left hand mode is on then primary is left hand.
     * @param minHoldDurationSeconds optional: minimum duration in seconds that the button must be held down to return true.
     */
    bool VRControllersManager::isPressHeldDown(const Hand hand, const vr::EVRButtonId button, const float minHoldDurationSeconds) const
    {
        return onHand(hand, getHand(hand), [&](const vr::ETrackedControllerRole role) {
            return isPressHeldDown(role, button, minHoldDurationSeconds);
        });
    }

    bool VRControllersManager::isPressHeldDown(const Hand hand, const int button, const float minHoldDurationSeconds) const
    {
        return isPressHeldDown(hand, static_cast<vr::EVRButtonId>(button), minHoldDurationSeconds);
    }

    bool VRControllersManager::isPressHeldDown(const vr::ETrackedControllerRole hand, const vr::EVRButtonId button, const float minHoldDurationSeconds) const
    {
        auto& state = get(hand);
        return state.isPressed(button) && state.getHeldDuration(button, _currentTime) >= minHoldDurationSeconds;
    }

    /**
     * Returns true if the specified button was just released
     * This will return true for ONE frame only when the button is first released.
     * Regular primary is right hand, but if left hand mode is on then primary is left hand.
     * @param maxHoldDurationSeconds optional: max duration in seconds that the button can be held before it is ignored for release.
     */
    bool VRControllersManager::isReleased(const Hand hand, const vr::EVRButtonId button, const float maxHoldDurationSeconds)
    {
        return onHand(hand, getHand(hand), [&](const vr::ETrackedControllerRole role) {
            return isReleased(role, button, maxHoldDurationSeconds);
        });
    }

    bool VRControllersManager::isReleased(const Hand hand, const int button, const float maxHoldDurationSeconds)
    {
        return isReleased(hand, static_cast<vr::EVRButtonId>(button), maxHoldDurationSeconds);
    }

    /**
     * Returns true on a tap: the button was just released after being held for less than 0.3 seconds.
     * This will return true for ONE frame only when the button is first released.
     * Regular primary is right hand, but if left hand mode is on then primary is left hand.
     */
    bool VRControllersManager::isTap(const Hand hand, const vr::EVRButtonId button)
    {
        return isReleased(hand, button, 0.3f);
    }

    bool VRControllersManager::isTap(const Hand hand, const int button)
    {
        return isReleased(hand, static_cast<vr::EVRButtonId>(button), 0.3f);
    }

    bool VRControllersManager::isReleased(const vr::ETrackedControllerRole hand, const vr::EVRButtonId button, const float maxHoldDurationSeconds)
    {
        auto& state = get(hand);
        const bool justReleased = state.justReleased(button, _currentTime, _debounceCooldown);
        return justReleased && state.getHeldDurationForRelease(button, _currentTime) < maxHoldDurationSeconds;
    }

    /**
     * Returns true if the button has been held longer than a threshold.
     * Regular primary is right hand, but if left hand mode is on then primary is left hand.
     * If <clear> false: will return true for EVERY frame when the button is pressed for longer then <durationSeconds>.
     * If <clear> true: will return true for ONE frame when the button is pressed for longer then <durationSeconds>.
     */
    bool VRControllersManager::isLongPressed(const Hand hand, const vr::EVRButtonId button, const float durationSeconds, const bool clear)
    {
        return onHand(hand, getHand(hand), [&](const vr::ETrackedControllerRole role) {
            return isLongPressed(role, button, durationSeconds, clear);
        });
    }

    bool VRControllersManager::isLongPressed(const vr::ETrackedControllerRole hand, const vr::EVRButtonId button, const float durationSeconds, const bool clear)
    {
        auto& state = get(hand);
        const bool isLongPressed = state.isPressed(button) && state.getHeldDuration(button, _currentTime) >= durationSeconds;
        if (clear && isLongPressed) {
            state.clearHeldDuration(button);
        }
        return isLongPressed;
    }

    /**
     * Returns true if the button was double pressed: pressed twice with less than <maxIntervalSeconds> between the two press-downs.
     * This will return true for ONE frame only, on the second press of the pair.
     * Regular primary is right hand, but if left hand mode is on then primary is left hand.
     */
    bool VRControllersManager::isDoublePressed(const Hand hand, const vr::EVRButtonId button, const float maxIntervalSeconds)
    {
        return onHand(hand, getHand(hand), [&](const vr::ETrackedControllerRole role) {
            return isDoublePressed(role, button, maxIntervalSeconds);
        });
    }

    bool VRControllersManager::isDoublePressed(const Hand hand, const int button, const float maxIntervalSeconds)
    {
        return isDoublePressed(hand, static_cast<vr::EVRButtonId>(button), maxIntervalSeconds);
    }

    bool VRControllersManager::isDoublePressed(const vr::ETrackedControllerRole hand, const vr::EVRButtonId button, const float maxIntervalSeconds)
    {
        return get(hand).justDoublePressed(button, _currentTime, maxIntervalSeconds);
    }

    /**
     * Retrieves analog axis value for the specified controller.
     * Regular primary is right hand, but if left hand mode is on then primary is left hand.
     */
    vr::VRControllerAxis_t VRControllersManager::getAxisValue(const Hand primaryHand, const Axis axis) const
    {
        return getAxisValue(getHand(primaryHand), axis);
    }

    vr::VRControllerAxis_t VRControllersManager::getAxisValue(const vr::ETrackedControllerRole hand, const Axis axis) const
    {
        return get(hand).getAxis(static_cast<uint32_t>(axis));
    }

    /**
     * Whether the axis steps in `direction` (one direction, or Any / UpDown / RightLeft for any of theirs): a push past
     * `threshold` steps at once, and held it repeats, first after max(cooldown, 0.35s), then every `cooldown`,
     * halved after 1s and quartered after 2.5s of holding when `accelerate`. The repeat is the axis's, shared by its
     * callers (see AxisRepeat).
     */
    bool VRControllersManager::isAxisPressed(const Hand primaryHand, const Axis axis, const Direction direction, const float threshold, const float cooldown, const bool accelerate)
    {
        return isAxisPressed(getHand(primaryHand), axis, direction, threshold, cooldown, accelerate);
    }

    bool VRControllersManager::isAxisPressed(const vr::ETrackedControllerRole hand, const Axis axis, const Direction direction, const float threshold, const float cooldown,
        const bool accelerate)
    {
        return get(hand).stepAxis(static_cast<uint32_t>(axis), direction, _currentTime, threshold, cooldown, accelerate).has_value();
    }

    /**
     * The direction the axis steps in, any of the four, by the same auto-repeat as isAxisPressed. Empty when this
     * check is not a step.
     */
    std::optional<Direction> VRControllersManager::getAxisPressedDirection(const Hand primaryHand, const Axis axis, const float threshold, const float cooldown,
        const bool accelerate)
    {
        return getAxisPressedDirection(getHand(primaryHand), axis, threshold, cooldown, accelerate);
    }

    std::optional<Direction> VRControllersManager::getAxisPressedDirection(const vr::ETrackedControllerRole hand, const Axis axis, const float threshold, const float cooldown,
        const bool accelerate)
    {
        return get(hand).stepAxis(static_cast<uint32_t>(axis), Direction::Any, _currentTime, threshold, cooldown, accelerate);
    }

    /**
     * Retrieves analog thumbstick value for the specified controller.
     * Regular primary is right hand, but if left hand mode is on then primary is left hand.
     */
    vr::VRControllerAxis_t VRControllersManager::getThumbstickValue(const Hand primaryHand) const
    {
        return getThumbstickValue(getHand(primaryHand));
    }

    vr::VRControllerAxis_t VRControllersManager::getThumbstickValue(const vr::ETrackedControllerRole hand) const
    {
        return get(hand).getAxis(static_cast<uint32_t>(Axis::Thumbstick));
    }

    /**
     * isAxisPressed of the thumbstick.
     */
    bool VRControllersManager::isThumbstickPressed(const Hand primaryHand, const Direction direction, const float threshold, const float cooldown, const bool accelerate)
    {
        return isThumbstickPressed(getHand(primaryHand), direction, threshold, cooldown, accelerate);
    }

    bool VRControllersManager::isThumbstickPressed(const vr::ETrackedControllerRole hand, const Direction direction, const float threshold, const float cooldown,
        const bool accelerate)
    {
        return isAxisPressed(hand, Axis::Thumbstick, direction, threshold, cooldown, accelerate);
    }

    /**
     * getAxisPressedDirection of the thumbstick.
     */
    std::optional<Direction> VRControllersManager::getThumbstickPressedDirection(const Hand primaryHand, const float threshold, const float cooldown, const bool accelerate)
    {
        return getThumbstickPressedDirection(getHand(primaryHand), threshold, cooldown, accelerate);
    }

    std::optional<Direction> VRControllersManager::getThumbstickPressedDirection(const vr::ETrackedControllerRole hand, const float threshold, const float cooldown,
        const bool accelerate)
    {
        return getAxisPressedDirection(hand, Axis::Thumbstick, threshold, cooldown, accelerate);
    }

    /**
     * Get the heading (yaw) of the specified controller in radians [0, 2π)
     * Regular primary is right hand, but if left hand mode is on then primary is left hand.
     */
    float VRControllersManager::getControllerHeading(const Hand primaryHand) const
    {
        return getControllerHeading(getHand(primaryHand));
    }

    float VRControllersManager::getControllerHeading(const vr::ETrackedControllerRole hand) const
    {
        return get(hand).getHeading();
    }

    /**
     * Get the relative heading difference between controller and HMD
     * Returns the angle in radians [-PI, PI] that the controller is pointing relative to HMD
     */
    float VRControllersManager::getControllerRelativeHeading(const Hand primaryHand) const
    {
        return getControllerRelativeHeading(getHand(primaryHand));
    }

    float VRControllersManager::getControllerRelativeHeading(const vr::ETrackedControllerRole hand) const
    {
        const float hmdHeading = getHMDHeading();
        const float controllerHeading = getControllerHeading(hand);

        // Calculate relative difference
        float diff = controllerHeading - hmdHeading;

        // Normalize to [-PI, PI] range
        if (diff > std::numbers::pi_v<float>) {
            diff -= 2.0f * std::numbers::pi_v<float>;
        } else if (diff < -std::numbers::pi_v<float>) {
            diff += 2.0f * std::numbers::pi_v<float>;
        }

        return diff;
    }

    /**
     * Get the heading (yaw) of the HMD in radians [0, 2π)
     */
    float VRControllersManager::getHMDHeading()
    {
        if (!vr::VRSystem()) {
            return 0.0f;
        }

        vr::TrackedDevicePose_t poses[vr::k_unMaxTrackedDeviceCount];
        vr::VRSystem()->GetDeviceToAbsoluteTrackingPose(vr::TrackingUniverseStanding, 0, poses, vr::k_unMaxTrackedDeviceCount);

        const auto& hmdPose = poses[vr::k_unTrackedDeviceIndex_Hmd];
        if (!hmdPose.bPoseIsValid) {
            return 0.0f;
        }

        // Extract the forward direction vector from the transformation matrix
        const vr::HmdMatrix34_t& mat = hmdPose.mDeviceToAbsoluteTracking;
        const float x = -mat.m[0][2];
        const float z = -mat.m[2][2];

        // Calculate yaw angle using atan2 and normalize to [0, 2π) range
        float heading = std::atan2(x, z);
        if (heading < 0) {
            heading += 2.0f * std::numbers::pi_v<float>;
        }

        return heading;
    }

    // Updates the controller state and tracks press transitions
    void VRControllersManager::ControllerState::update(const vr::TrackedDeviceIndex_t newIndex, const float now, const vr::ETrackedControllerRole role,
        const ControllerStateAdjuster& adjuster)
    {
        if (newIndex == vr::k_unTrackedDeviceIndexInvalid || !vr::VRSystem()) {
            valid = false;
            return;
        }

        previous = current;
        {
            // Mark this as our own read so VRControllersSuppressor returns raw (unsuppressed) state,
            // even when another mod hooks the same IVRSystem vtable slot outside ours.
            const SelfControllerReadScope selfRead;
            valid = vr::VRSystem()->GetControllerStateWithPose(vr::TrackingUniverseStanding, newIndex, &current, sizeof(current), &pose);
        }
        if (!valid) {
            return;
        }
        if (adjuster) {
            adjuster(role, current);
        }

        // Update press start times for all button transitions
        for (int b = vr::k_EButton_System; b <= vr::k_EButton_Max; ++b) {
            auto button = static_cast<vr::EVRButtonId>(b);
            const bool isNowPressed = (current.ulButtonPressed & vr::ButtonMaskFromId(button)) != 0;
            const bool wasPressed = (previous.ulButtonPressed & vr::ButtonMaskFromId(button)) != 0;

            if (isNowPressed && !wasPressed) {
                pressStartTimes[button] = now;
            } else if (!isNowPressed && wasPressed) {
                if (auto node = pressStartTimes.extract(button)) {
                    pressStartTimesForRelease.insert(std::move(node));
                }
            } else {
                pressStartTimesForRelease.erase(button);
            }
        }
    }

    void VRControllersManager::ControllerState::reset()
    {
        index = vr::k_unTrackedDeviceIndexInvalid;
        current = {};
        previous = {};
        pose = {};
        valid = false;
        pressStartTimes.clear();
        pressStartTimesForRelease.clear();
        lastPressTime.clear();
        lastReleaseTime.clear();
        lastPressDownTime.clear();
        longPressHandled.clear();
        for (auto& repeat : axisRepeat) {
            repeat.reset();
        }
    }

    bool VRControllersManager::ControllerState::isPressed(const vr::EVRButtonId button) const
    {
        return valid && current.ulButtonPressed & vr::ButtonMaskFromId(button);
    }

    bool VRControllersManager::ControllerState::isTouching(const vr::EVRButtonId button) const
    {
        return valid && current.ulButtonTouched & vr::ButtonMaskFromId(button);
    }

    bool VRControllersManager::ControllerState::justPressed(const vr::EVRButtonId button, const float now, const float debounceCooldown)
    {
        if (!valid) {
            return false;
        }
        const auto mask = vr::ButtonMaskFromId(button);
        const bool wasJustPressed = !(previous.ulButtonPressed & mask) && current.ulButtonPressed & mask;
        return wasJustPressed && checkDebounce(lastPressTime[button], now, debounceCooldown);
    }

    bool VRControllersManager::ControllerState::justReleased(const vr::EVRButtonId button, const float now, const float debounceCooldown)
    {
        const auto mask = vr::ButtonMaskFromId(button);
        if ((!valid || longPressHandled[button]) && !(current.ulButtonPressed & mask)) {
            longPressHandled[button] = false;
            return false;
        }
        const bool wasJustReleased = previous.ulButtonPressed & mask && !(current.ulButtonPressed & mask);
        return wasJustReleased && checkDebounce(lastReleaseTime[button], now, debounceCooldown);
    }

    bool VRControllersManager::ControllerState::justDoublePressed(const vr::EVRButtonId button, const float now, const float maxInterval)
    {
        if (!valid) {
            return false;
        }
        const auto mask = vr::ButtonMaskFromId(button);
        const bool wasJustPressed = !(previous.ulButtonPressed & mask) && current.ulButtonPressed & mask;
        if (!wasJustPressed) {
            return false;
        }
        // Second press-down within the interval since the first -> double press.
        // Clear the stored time so a third quick press starts a new sequence rather than re-firing.
        const auto it = lastPressDownTime.find(button);
        if (it != lastPressDownTime.end() && now - it->second <= maxInterval) {
            lastPressDownTime.erase(it);
            return true;
        }
        // First press (or too slow to pair) -> record it as the start of a potential double press.
        lastPressDownTime[button] = now;
        return false;
    }

    bool VRControllersManager::ControllerState::checkDebounce(float& lastTime, const float now, const float cooldown)
    {
        if (now - lastTime < cooldown) {
            return false;
        }
        lastTime = now;
        return true;
    }

    vr::VRControllerAxis_t VRControllersManager::ControllerState::getAxis(const uint32_t axisIndex) const
    {
        if (!valid || axisIndex >= vr::k_unControllerStateAxisCount) {
            return {};
        }
        return current.rAxis[axisIndex];
    }

    /**
     * The direction of a step of the axis for a caller that takes `accepted` (one direction, or Any / UpDown /
     * RightLeft), by the axis's shared auto-repeat (AxisRepeat): at once on a fresh push, then repeating while it is
     * held, faster the longer it is held when `accelerate`. Empty when this check is not a step.
     */
    std::optional<Direction> VRControllersManager::ControllerState::stepAxis(const uint32_t axisIndex, const Direction accepted, const float now, const float threshold,
        const float cooldown, const bool accelerate)
    {
        if (!valid || axisIndex >= std::size(axisRepeat)) {
            return std::nullopt;
        }
        const auto axis = getAxis(axisIndex);
        return axisRepeat[axisIndex].step(axis.x, axis.y, now, threshold, cooldown, accelerate, accepted);
    }

    float VRControllersManager::ControllerState::getHeldDuration(const vr::EVRButtonId button, const float now) const
    {
        const auto it = pressStartTimes.find(button);
        if (it == pressStartTimes.end()) {
            return 0.0f;
        }
        return now - it->second;
    }

    void VRControllersManager::ControllerState::clearHeldDuration(const vr::EVRButtonId button)
    {
        pressStartTimes.erase(button);
        // Mark long press as handled so isReleased won't fire
        longPressHandled[button] = true;
    }

    float VRControllersManager::ControllerState::getHeldDurationForRelease(const vr::EVRButtonId button, const float now) const
    {
        const auto it = pressStartTimesForRelease.find(button);
        if (it == pressStartTimesForRelease.end()) {
            return 0.0f;
        }
        return now - it->second;
    }

    /**
     * Get the current heading (yaw) of the controller in radians [0, 2π)
     */
    float VRControllersManager::ControllerState::getHeading() const
    {
        if (!pose.bPoseIsValid) {
            return 0.0f;
        }

        const vr::HmdMatrix34_t& mat = pose.mDeviceToAbsoluteTracking;

        // Extract the forward direction vector from the transformation matrix
        // The forward direction is the negative Z axis in VR coordinate space
        const float x = -mat.m[0][2];
        const float z = -mat.m[2][2];

        // Calculate yaw angle using atan2 and normalize to [0, 2π) range
        float heading = std::atan2(x, z);
        if (heading < 0) {
            heading += 2.0f * std::numbers::pi_v<float>;
        }

        return heading;
    }

    // Returns a time value in seconds since static program start
    float VRControllersManager::getCurrentTimeSeconds()
    {
        static const auto START = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        const std::chrono::duration<float> elapsed = now - START;
        return elapsed.count();
    }

    // Helpers to access left or right controller states
    const VRControllersManager::ControllerState& VRControllersManager::get(const vr::ETrackedControllerRole hand) const
    {
        return hand == vr::TrackedControllerRole_LeftHand ? _left : _right;
    }

    VRControllersManager::ControllerState& VRControllersManager::get(const vr::ETrackedControllerRole hand)
    {
        return hand == vr::TrackedControllerRole_LeftHand ? _left : _right;
    }

    /**
     * The controller of a hand, by the left-handed setting. Hand::Any has no one controller: a button query asks both
     * (onHand), and an axis or heading query of it reads the right one.
     */
    inline vr::ETrackedControllerRole VRControllersManager::getHand(const Hand hand) const
    {
        switch (hand) {
        case Hand::Primary:
            return _leftHanded ? vr::TrackedControllerRole_LeftHand : vr::TrackedControllerRole_RightHand;
        case Hand::Offhand:
            return _leftHanded ? vr::TrackedControllerRole_RightHand : vr::TrackedControllerRole_LeftHand;
        case Hand::Right:
            return vr::TrackedControllerRole_RightHand;
        case Hand::Left:
            return vr::TrackedControllerRole_LeftHand;
        case Hand::Any:
            break;
        }
        return vr::TrackedControllerRole_RightHand;
    }
}
