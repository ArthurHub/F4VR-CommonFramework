#include <catch2/catch_test_macros.hpp>

#include "vr/input/VRControllersHaptic.h"

using namespace f4cf::input;

TEST_CASE("VRControllersHaptic: nothing plays on a hand until a pattern is triggered on it")
{
    const auto& haptics = VRControllersHaptic::get();

    REQUIRE_FALSE(haptics.isPlaying(vr::TrackedControllerRole_LeftHand));
    REQUIRE_FALSE(haptics.isPlaying(vr::TrackedControllerRole_RightHand));
}
