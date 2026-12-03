#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace f4cf::input
{
    /**
     * Library of named haptic patterns, loosely modeled on the Apple Watch / iOS haptic vocabulary
     * (WKHapticType, UIImpactFeedbackGenerator, UINotificationFeedbackGenerator) so different
     * operations get a distinct, recognizable feel. Keyframes for each live in HapticPatterns.cpp.
     */
    enum class HapticPattern : std::uint8_t
    {
        Tick, // lightest single tap - selection change, scroll detent
        Click, // crisp single tap - button press acknowledgement
        DoubleClick, // two quick equal taps - toggle on, mode switch
        TripleClick, // three quick equal taps - special/rare action
        Success, // light tap then a stronger one (rising) - operation completed
        Warning, // strong tap then a weaker one (falling) - attention needed
        Error, // two short buzzes then a long strong one - operation failed
        Notification, // long buzz then two light taps - something happened elsewhere
        Start, // ramp up into a hold - continuous operation began
        Stop, // hold then ramp down - continuous operation ended
        RampUp, // long smooth low-to-high ramp - charging / filling
        RampDown, // long smooth high-to-low ramp - draining / powering off
        Heartbeat1, // one lub-dub beat - alive/active indicator
        Heartbeat2, // two lub-dub beats - alive/active indicator
        Heartbeat3, // three lub-dub beats - alive/active indicator
        Buzz, // short constant rumble - generic feedback
        MidBuzz, // mid constant rumble - moderate emphasis
        LongBuzz, // long constant rumble - heavy emphasis
    };

    // Parse a HapticPattern from config text
    std::optional<HapticPattern> parseHapticPattern(std::string_view text);

    /**
     * One keyframed step of a haptic pattern. Intensity is linearly interpolated from
     * `startIntensity` to `endIntensity` (both 0..1) over `duration` seconds; equal values give a
     * constant buzz, zero values give a silent gap between pulses.
     */
    struct HapticSegment
    {
        float duration = 0.1f; // seconds
        float startIntensity = 0.3f; // 0..1
        float endIntensity = 0.3f; // 0..1
    };

    std::span<const HapticSegment> getHapticPattern(HapticPattern pattern);
}
