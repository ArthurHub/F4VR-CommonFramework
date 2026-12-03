#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <vector>

namespace f4cf::game
{
    /**
     * Work handed to the game thread from any other: a hook on another thread, a render callback, a file watcher. It
     * runs at the start of the mod's next frame, before onFrameUpdate, in the order handed. Plain std.
     */
    class GameThreadQueue
    {
    public:
        static GameThreadQueue& get()
        {
            static GameThreadQueue instance;
            return instance;
        }

        bool post(std::move_only_function<void()> task);

        // Internal: ModBase calls these, on the game thread.

        /**
         * Whether anything waits: one relaxed load, for the frame to skip the queue while it is empty.
         */
        bool hasWork() const
        {
            return _hasWork.load(std::memory_order_relaxed);
        }

        void drain();
        void setAccepting(bool accepting);

    private:
        GameThreadQueue() = default;

        // guards the tasks and whether they are taken
        std::mutex _lock;
        std::vector<std::move_only_function<void()>> _tasks;
        bool _accepting = false;
        std::atomic<bool> _hasWork{ false };
    };

    /**
     * Run the task on the game thread, at the start of the mod's next frame: the facade of GameThreadQueue::post.
     */
    inline bool runOnGameThread(std::move_only_function<void()> task)
    {
        return GameThreadQueue::get().post(std::move(task));
    }
}
