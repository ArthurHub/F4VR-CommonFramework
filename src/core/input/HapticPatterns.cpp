#include "HapticPatterns.h"

#include <string>
#include <unordered_map>

#include "core/common/CommonUtils.h"

namespace
{
    using f4cf::input::HapticSegment;

    // --- Pattern library keyframes: { duration sec, start intensity, end intensity } ---
    // Timing granularity is one frame (~11ms at 90Hz): segments shorter than a frame still produce
    // exactly one pulse, and silent gaps should be >= ~50ms to be clearly felt as separation.

    constexpr HapticSegment PATTERN_TICK[] = { { 0.02f, 0.25f, 0.25f } };
    constexpr HapticSegment PATTERN_CLICK[] = { { 0.03f, 0.7f, 0.7f } };
    constexpr HapticSegment PATTERN_DOUBLE_CLICK[] = { { 0.03f, 0.5f, 0.5f }, { 0.05f, 0.0f, 0.0f }, { 0.03f, 0.5f, 0.5f } };
    constexpr HapticSegment PATTERN_TRIPLE_CLICK[] = { { 0.03f, 0.5f, 0.5f }, { 0.05f, 0.0f, 0.0f }, { 0.03f, 0.5f, 0.5f }, { 0.08f, 0.0f, 0.0f }, { 0.03f, 0.5f, 0.5f } };
    constexpr HapticSegment PATTERN_SUCCESS[] = { { 0.05f, 0.3f, 0.3f }, { 0.05f, 0.0f, 0.0f }, { 0.08f, 0.8f, 0.8f } };
    constexpr HapticSegment PATTERN_WARNING[] = { { 0.06f, 0.9f, 0.9f }, { 0.05f, 0.0f, 0.0f }, { 0.2f, 0.3f, 0.3f } };
    constexpr HapticSegment PATTERN_ERROR[] = { { 0.05f, 0.6f, 0.6f }, { 0.06f, 0.0f, 0.0f }, { 0.05f, 0.6f, 0.6f }, { 0.06f, 0.0f, 0.0f }, { 0.16f, 1.0f, 1.0f } };
    constexpr HapticSegment PATTERN_NOTIFICATION[] = { { 0.1f, 0.7f, 0.7f }, { 0.12f, 0.0f, 0.0f }, { 0.03f, 0.4f, 0.4f }, { 0.12f, 0.0f, 0.0f }, { 0.03f, 0.3f, 0.3f } };
    constexpr HapticSegment PATTERN_START[] = { { 0.5f, 0.0f, 1.0f }, { 0.1f, 1.0f, 1.0f } };
    constexpr HapticSegment PATTERN_STOP[] = { { 0.1f, 1.0f, 0.8f }, { 0.5f, 0.8f, 0.0f } };
    constexpr HapticSegment PATTERN_RAMP_UP[] = { { 0.6f, 0.0f, 1.0f } };
    constexpr HapticSegment PATTERN_RAMP_DOWN[] = { { 0.6f, 1.0f, 0.0f } };
    constexpr HapticSegment PATTERN_HEARTBEAT_1[] = { { 0.08f, 0.8f, 0.8f }, { 0.1f, 0.0f, 0.0f }, { 0.06f, 0.45f, 0.45f } };
    constexpr HapticSegment PATTERN_HEARTBEAT_2[] = { { 0.08f, 0.8f, 0.8f },
        { 0.1f, 0.0f, 0.0f },
        { 0.06f, 0.45f, 0.45f },
        { 0.4f, 0.0f, 0.0f },
        { 0.08f, 0.8f, 0.8f },
        { 0.1f, 0.0f, 0.0f },
        { 0.06f, 0.45f, 0.45f } };
    constexpr HapticSegment PATTERN_HEARTBEAT_3[] = { { 0.08f, 0.8f, 0.8f },
        { 0.1f, 0.0f, 0.0f },
        { 0.06f, 0.45f, 0.45f },
        { 0.4f, 0.0f, 0.0f },
        { 0.08f, 0.8f, 0.8f },
        { 0.1f, 0.0f, 0.0f },
        { 0.06f, 0.45f, 0.45f },
        { 0.4f, 0.0f, 0.0f },
        { 0.08f, 0.8f, 0.8f },
        { 0.1f, 0.0f, 0.0f },
        { 0.06f, 0.45f, 0.45f } };
    constexpr HapticSegment PATTERN_BUZZ[] = { { 0.25f, 0.5f, 0.5f } };
    constexpr HapticSegment PATTERN_MID_BUZZ[] = { { 0.5f, 0.5f, 0.5f } };
    constexpr HapticSegment PATTERN_LONG_BUZZ[] = { { 0.7f, 0.6f, 0.6f } };
}

namespace f4cf::input
{

    /**
     * The keyframes behind a named pattern.
     */
    std::span<const HapticSegment> getHapticPattern(const HapticPattern pattern)
    {
        switch (pattern) {
        case HapticPattern::Tick:
            return PATTERN_TICK;
        case HapticPattern::Click:
            return PATTERN_CLICK;
        case HapticPattern::DoubleClick:
            return PATTERN_DOUBLE_CLICK;
        case HapticPattern::TripleClick:
            return PATTERN_TRIPLE_CLICK;
        case HapticPattern::Success:
            return PATTERN_SUCCESS;
        case HapticPattern::Warning:
            return PATTERN_WARNING;
        case HapticPattern::Error:
            return PATTERN_ERROR;
        case HapticPattern::Notification:
            return PATTERN_NOTIFICATION;
        case HapticPattern::Start:
            return PATTERN_START;
        case HapticPattern::Stop:
            return PATTERN_STOP;
        case HapticPattern::RampUp:
            return PATTERN_RAMP_UP;
        case HapticPattern::RampDown:
            return PATTERN_RAMP_DOWN;
        case HapticPattern::Heartbeat1:
            return PATTERN_HEARTBEAT_1;
        case HapticPattern::Heartbeat2:
            return PATTERN_HEARTBEAT_2;
        case HapticPattern::Heartbeat3:
            return PATTERN_HEARTBEAT_3;
        case HapticPattern::Buzz:
            return PATTERN_BUZZ;
        case HapticPattern::MidBuzz:
            return PATTERN_MID_BUZZ;
        case HapticPattern::LongBuzz:
            return PATTERN_LONG_BUZZ;
        default:
            return PATTERN_CLICK;
        }
    }

    /**
     * Case-insensitive name -> HapticPattern lookup for config text. Separators (space / underscore /
     * hyphen) are stripped so "DoubleClick", "double click", and "double_click" all resolve. "none" / "off"
     * / empty map to std::nullopt (no haptic); an unknown name also yields nullopt (logged), so a typo
     * silently disables rather than firing an unexpected pattern.
     */
    std::optional<HapticPattern> parseHapticPattern(const std::string_view text)
    {
        const std::string key = common::normalizeConfigToken(text);

        if (key.empty() || key == "none" || key == "off") {
            return std::nullopt;
        }

        static const std::unordered_map<std::string_view, HapticPattern> table = {
            { "tick", HapticPattern::Tick },
            { "click", HapticPattern::Click },
            { "doubleclick", HapticPattern::DoubleClick },
            { "tripleclick", HapticPattern::TripleClick },
            { "success", HapticPattern::Success },
            { "warning", HapticPattern::Warning },
            { "error", HapticPattern::Error },
            { "notification", HapticPattern::Notification },
            { "start", HapticPattern::Start },
            { "stop", HapticPattern::Stop },
            { "rampup", HapticPattern::RampUp },
            { "rampdown", HapticPattern::RampDown },
            { "heartbeat1", HapticPattern::Heartbeat1 },
            { "heartbeat2", HapticPattern::Heartbeat2 },
            { "heartbeat3", HapticPattern::Heartbeat3 },
            { "buzz", HapticPattern::Buzz },
            { "midbuzz", HapticPattern::MidBuzz },
            { "longbuzz", HapticPattern::LongBuzz },
        };

        if (const auto it = table.find(key); it != table.end()) {
            return it->second;
        }
        logger::warn("parseHapticPattern: unrecognized haptic '{}' - treating as none", key);
        return std::nullopt;
    }
}
