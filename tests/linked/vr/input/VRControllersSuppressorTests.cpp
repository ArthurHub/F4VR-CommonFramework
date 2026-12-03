#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>

#include <nlohmann/json.hpp>

#include "core/input/InputBindingParser.h"
#include "vr/input/VRControllersSuppressor.h"

using namespace f4cf::input;

namespace
{
    /**
     * The suppressor of the process, with no owner: every test starts from a clean slate, as a new game session does.
     * The masks are what the hook would apply; nothing here installs it or calls OpenVR.
     */
    VRControllersSuppressor& cleanSuppressor()
    {
        auto& suppressor = VRControllersSuppressor::get();
        suppressor.reset();
        return suppressor;
    }

    /**
     * One physical hand's effective mask of a kind ("buttons", "axes" or "invertedAxes"), by the binding grammar's names.
     */
    nlohmann::json effective(const VRControllersSuppressor& suppressor, const char* side, const char* kind)
    {
        return suppressor.toJson()["effective"][side][kind];
    }

    bool contains(const nlohmann::json& names, const std::string& name)
    {
        return std::ranges::find(names, nlohmann::json(name)) != names.end();
    }
}

TEST_CASE("VRControllersSuppressor: a button two owners suppress stays suppressed until both release it")
{
    auto& suppressor = cleanSuppressor();

    suppressor.suppress("a", Hand::Right, vr::k_EButton_A);
    suppressor.suppress("b", Hand::Right, vr::k_EButton_A);
    suppressor.release("a", Hand::Right, vr::k_EButton_A);

    REQUIRE(suppressor.isSuppressed(Hand::Right, vr::k_EButton_A));
    REQUIRE_FALSE(suppressor.isSuppressedBy("a", Hand::Right, vr::k_EButton_A));
    REQUIRE(suppressor.isSuppressedBy("b", Hand::Right, vr::k_EButton_A));

    suppressor.release("b", Hand::Right, vr::k_EButton_A);

    REQUIRE_FALSE(suppressor.isSuppressed(Hand::Right, vr::k_EButton_A));
    REQUIRE(suppressor.toJson()["owners"].empty());
}

TEST_CASE("VRControllersSuppressor: a release by an owner that suppresses nothing changes nothing")
{
    auto& suppressor = cleanSuppressor();
    suppressor.suppress("a", Hand::Left, vr::k_EButton_Grip);

    suppressor.release("other", Hand::Left, vr::k_EButton_Grip);
    suppressor.release("other");

    REQUIRE(suppressor.isSuppressed(Hand::Left, vr::k_EButton_Grip));
    REQUIRE(suppressor.toJson()["owners"].size() == 1);
}

TEST_CASE("VRControllersSuppressor: an analog-backed button suppresses its axis too, so the game can't read the press from it")
{
    auto& suppressor = cleanSuppressor();

    SECTION("the trigger")
    {
        suppressor.suppress("a", Hand::Right, vr::k_EButton_SteamVR_Trigger);
        REQUIRE(contains(effective(suppressor, "right", "axes"), axisName(Axis::Trigger)));

        suppressor.release("a", Hand::Right, vr::k_EButton_SteamVR_Trigger);
        REQUIRE(effective(suppressor, "right", "axes").empty());
    }
    SECTION("the grip, whose pull is an axis of its own")
    {
        suppressor.suppress("a", Hand::Left, vr::k_EButton_Grip);
        REQUIRE(contains(effective(suppressor, "left", "axes"), axisName(Axis::Grip)));
    }
    SECTION("a button with no axis behind it")
    {
        suppressor.suppress("a", Hand::Left, vr::k_EButton_A);
        REQUIRE(effective(suppressor, "left", "axes").empty());
    }
}

TEST_CASE("VRControllersSuppressor: the primary hand is the right one, unless the player is left-handed")
{
    auto& suppressor = cleanSuppressor();

    suppressor.suppress("a", Hand::Primary, vr::k_EButton_A);
    suppressor.suppress("a", Hand::Offhand, vr::k_EButton_ApplicationMenu);

    REQUIRE(suppressor.isSuppressed(Hand::Right, vr::k_EButton_A));
    REQUIRE_FALSE(suppressor.isSuppressed(Hand::Left, vr::k_EButton_A));
    REQUIRE(suppressor.isSuppressed(Hand::Left, vr::k_EButton_ApplicationMenu));
}

TEST_CASE("VRControllersSuppressor: a binding of any hand suppresses its input on both")
{
    auto& suppressor = cleanSuppressor();
    InputBinding binding;
    binding.hand = Hand::Any;
    binding.button = vr::k_EButton_A;

    suppressor.suppress("a", binding);

    REQUIRE(suppressor.isSuppressed(Hand::Left, vr::k_EButton_A));
    REQUIRE(suppressor.isSuppressed(Hand::Right, vr::k_EButton_A));

    suppressor.release("a", binding);

    REQUIRE(suppressor.toJson()["owners"].empty());
}

TEST_CASE("VRControllersSuppressor: a button suppressed on any hand is suppressed on both")
{
    auto& suppressor = cleanSuppressor();

    suppressor.suppress("a", Hand::Any, vr::k_EButton_Grip);

    REQUIRE(suppressor.isSuppressed(Hand::Left, vr::k_EButton_Grip));
    REQUIRE(suppressor.isSuppressed(Hand::Right, vr::k_EButton_Grip));
    REQUIRE(suppressor.isSuppressedBy("a", Hand::Any, vr::k_EButton_Grip));

    suppressor.release("a", Hand::Any, vr::k_EButton_Grip);

    REQUIRE_FALSE(suppressor.isSuppressed(Hand::Any, vr::k_EButton_Grip));
    REQUIRE(suppressor.toJson()["owners"].empty());
}

TEST_CASE("VRControllersSuppressor: an inverted axis is the owner's until it stops inverting it")
{
    auto& suppressor = cleanSuppressor();

    suppressor.setAxisInverted("a", Hand::Left, Axis::Thumbstick, true);

    REQUIRE(contains(effective(suppressor, "left", "invertedAxes"), axisName(Axis::Thumbstick)));
    REQUIRE(effective(suppressor, "left", "axes").empty());

    suppressor.setAxisInverted("a", Hand::Left, Axis::Thumbstick, false);

    REQUIRE(effective(suppressor, "left", "invertedAxes").empty());
    REQUIRE(suppressor.toJson()["owners"].empty());
}

TEST_CASE("VRControllersSuppressor: an owner's release drops all it suppressed, and reset drops every owner")
{
    auto& suppressor = cleanSuppressor();
    suppressor.suppressAll("a");
    suppressor.suppress("b", Hand::Right, vr::k_EButton_A);

    suppressor.release("a");

    REQUIRE_FALSE(suppressor.isSuppressed(Hand::Left, vr::k_EButton_A));
    REQUIRE(suppressor.isSuppressed(Hand::Right, vr::k_EButton_A));
    REQUIRE(effective(suppressor, "left", "axes").empty());

    suppressor.reset();

    REQUIRE_FALSE(suppressor.isSuppressed(Hand::Right, vr::k_EButton_A));
    REQUIRE(suppressor.toJson()["owners"].empty());
}
