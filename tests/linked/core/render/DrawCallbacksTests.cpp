#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <string>
#include <vector>

#include "core/render/DrawCallbacks.h"

using namespace f4cf::render;
using f4cf::render::internal::DrawCallbackEntry;
using f4cf::render::internal::DrawCallbacks;

namespace
{
    /**
     * Run the active callbacks whose name starts with the test's prefix, as a host draws them, and return the names in
     * the order they ran. The table is the process's and keeps every test's callbacks, so each test draws only its own.
     */
    std::vector<std::string> draw(const std::string& prefix)
    {
        std::vector<std::string> ran;
        DrawCallbacks::get().run(
            DrawFrame{},
            nullptr,
            [&](const DrawCallbackEntry& entry) {
                return entry.name.starts_with(prefix);
            },
            [&](const DrawCallbackEntry& entry) {
                ran.push_back(entry.name);
            });
        return ran;
    }

    /**
     * Register an active callback that does nothing, under a name, at a painter order.
     */
    DrawCallbackId addActive(const std::string& name, const int order)
    {
        const auto id = registerDrawCallback(
            name,
            [](const DrawFrame&) {
            },
            order);
        setDrawCallbackActive(id, true, false);
        return id;
    }
}

TEST_CASE("DrawCallbacks: the active callbacks draw in painter order, whatever order they were registered in")
{
    const auto top = addActive("order.debug", DRAW_ORDER_DEBUG);
    const auto under = addActive("order.hints", DRAW_ORDER_HINTS);
    const auto middle = addActive("order.panels", DRAW_ORDER_PANELS);

    REQUIRE(draw("order.") == std::vector<std::string>{ "order.hints", "order.panels", "order.debug" });

    for (const auto id : { top, under, middle }) {
        setDrawCallbackActive(id, false);
    }
}

TEST_CASE("DrawCallbacks: a callback starts dormant, and draws only while it is active")
{
    const auto id = registerDrawCallback(
        "dormant.one",
        [](const DrawFrame&) {
        },
        DRAW_ORDER_DEFAULT);

    REQUIRE(draw("dormant.").empty());

    setDrawCallbackActive(id, true);
    REQUIRE(draw("dormant.") == std::vector<std::string>{ "dormant.one" });

    setDrawCallbackActive(id, false);
    REQUIRE(draw("dormant.").empty());
}

TEST_CASE("DrawCallbacks: a callback that throws is dropped for the session, and the others still draw")
{
    int drawn = 0;
    const auto thrower = registerDrawCallback(
        "throws.bad",
        [](const DrawFrame&) {
            throw std::runtime_error("broken");
        },
        DRAW_ORDER_HINTS);
    const auto good = registerDrawCallback(
        "throws.good",
        [&](const DrawFrame&) {
            drawn++;
        },
        DRAW_ORDER_PANELS);
    setDrawCallbackActive(thrower, true);
    setDrawCallbackActive(good, true);

    draw("throws.");
    REQUIRE(drawn == 1);

    // the thrower is dormant now, and only the good one draws
    REQUIRE(draw("throws.") == std::vector<std::string>{ "throws.good" });
    REQUIRE(drawn == 2);

    setDrawCallbackActive(good, false);
}

TEST_CASE("DrawCallbacks: the scene depth is read while an active callback reads it")
{
    const auto id = registerDrawCallback(
        "depth.one",
        [](const DrawFrame&) {
        },
        DRAW_ORDER_DEFAULT);
    // the other tests leave their callbacks dormant, so this one is the only active one
    REQUIRE_FALSE(DrawCallbacks::get().anyActive());

    setDrawCallbackActive(id, true, true);
    REQUIRE(DrawCallbacks::get().anyActive());
    REQUIRE(DrawCallbacks::get().sceneDepthRead());

    setDrawCallbackActive(id, true, false);
    REQUIRE_FALSE(DrawCallbacks::get().sceneDepthRead());

    setDrawCallbackActive(id, false);
    REQUIRE_FALSE(DrawCallbacks::get().anyActive());
}

TEST_CASE("DrawCallbacks: an empty callback is refused")
{
    REQUIRE(registerDrawCallback("empty.one", nullptr, DRAW_ORDER_DEFAULT) == INVALID_DRAW_CALLBACK);
}
