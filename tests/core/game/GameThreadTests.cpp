#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "core/game/GameThread.h"

using f4cf::game::GameThreadQueue;
using f4cf::game::runOnGameThread;

namespace
{
    /**
     * The one queue, emptied and taking tasks, as the mod's frame has it while it runs.
     */
    GameThreadQueue& freshQueue()
    {
        auto& queue = GameThreadQueue::get();
        queue.setAccepting(false);
        queue.setAccepting(true);
        return queue;
    }
}

TEST_CASE("GameThread: tasks run at the drain, in the order handed")
{
    auto& queue = freshQueue();
    std::string ran;
    REQUIRE(runOnGameThread([&] {
        ran += "a";
    }));
    REQUIRE(runOnGameThread([&] {
        ran += "b";
    }));
    CHECK(ran.empty());
    CHECK(queue.hasWork());

    queue.drain();
    CHECK(ran == "ab");
    CHECK_FALSE(queue.hasWork());

    queue.drain();
    CHECK(ran == "ab");
}

TEST_CASE("GameThread: a task that hands another runs it at the next drain, not this one")
{
    auto& queue = freshQueue();
    int runs = 0;
    std::function<void()> again = [&] {
        ++runs;
        runOnGameThread([&] {
            again();
        });
    };
    REQUIRE(runOnGameThread([&] {
        again();
    }));

    queue.drain();
    CHECK(runs == 1);
    queue.drain();
    CHECK(runs == 2);
    queue.setAccepting(false);
}

TEST_CASE("GameThread: a task may own what only moves")
{
    auto& queue = freshQueue();
    int seen = 0;
    REQUIRE(runOnGameThread([value = std::make_unique<int>(7), &seen] {
        seen = *value;
    }));
    queue.drain();
    CHECK(seen == 7);
}

TEST_CASE("GameThread: while no frame takes tasks, they are refused, and those waiting are dropped")
{
    auto& queue = freshQueue();
    bool ran = false;
    auto owned = std::make_shared<int>(0);
    REQUIRE(runOnGameThread([&ran, owned] {
        ran = true;
    }));
    CHECK(owned.use_count() == 2);

    queue.setAccepting(false);
    CHECK(owned.use_count() == 1);
    CHECK_FALSE(queue.hasWork());
    CHECK_FALSE(runOnGameThread([&] {
        ran = true;
    }));

    queue.setAccepting(true);
    queue.drain();
    CHECK_FALSE(ran);
}

TEST_CASE("GameThread: an empty task is refused")
{
    freshQueue();
    CHECK_FALSE(runOnGameThread({}));
}

TEST_CASE("GameThread: a task that throws leaves the rest of its drain unrun, and the next drain is fresh")
{
    auto& queue = freshQueue();
    std::vector<int> ran;
    REQUIRE(runOnGameThread([] {
        throw std::runtime_error("broken");
    }));
    REQUIRE(runOnGameThread([&] {
        ran.push_back(1);
    }));
    CHECK_THROWS_AS(queue.drain(), std::runtime_error);
    CHECK(ran.empty());

    REQUIRE(runOnGameThread([&] {
        ran.push_back(2);
    }));
    queue.drain();
    CHECK(ran == std::vector{ 2 });
}

TEST_CASE("GameThread: tasks handed from other threads all run")
{
    auto& queue = freshQueue();
    std::atomic<int> count{ 0 };
    {
        std::vector<std::jthread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&] {
                for (int i = 0; i < 250; ++i) {
                    runOnGameThread([&] {
                        ++count;
                    });
                }
            });
        }
    }
    queue.drain();
    CHECK(count == 1000);
}
