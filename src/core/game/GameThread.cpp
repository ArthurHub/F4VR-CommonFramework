#include "GameThread.h"

namespace f4cf::game
{
    /**
     * Queue the task for the start of the mod's next frame. Any thread. False, and the task dropped, while no frame takes
     * it: a mod without the frame hook (ModBase::Settings::setupMainGameLoop), and one whose frame is stopped after it
     * threw. F4SE's task interface is no substitute, as on Fallout 4 VR it runs tasks on worker threads.
     */
    bool GameThreadQueue::post(std::move_only_function<void()> task)
    {
        if (!task) {
            return false;
        }
        std::lock_guard lock(_lock);
        if (!_accepting) {
            return false;
        }
        _tasks.push_back(std::move(task));
        _hasWork.store(true, std::memory_order_relaxed);
        return true;
    }

    /**
     * Run the tasks queued until now, in order. One a task queues runs in the next frame, so a task that queues itself
     * runs once a frame rather than forever. A task that throws leaves the rest of this frame's unrun, and the exception
     * goes on to the frame, which stops the mod as any exception from it does.
     */
    void GameThreadQueue::drain()
    {
        std::vector<std::move_only_function<void()>> tasks;
        {
            std::lock_guard lock(_lock);
            tasks.swap(_tasks);
            _hasWork.store(false, std::memory_order_relaxed);
        }
        for (auto& task : tasks) {
            task();
        }
    }

    /**
     * Take tasks from now on, or stop taking them and drop those waiting: while the mod's frame runs, and not while it
     * is stopped, when they would wait for a frame that may never come.
     */
    void GameThreadQueue::setAccepting(const bool accepting)
    {
        // destroyed after the lock is let go, so a task's destructor may post
        std::vector<std::move_only_function<void()>> dropped;
        std::lock_guard lock(_lock);
        _accepting = accepting;
        if (!accepting) {
            dropped.swap(_tasks);
            _hasWork.store(false, std::memory_order_relaxed);
        }
    }
}
