#pragma once

#include "GameRuntime.h"
#include "ModBase.h"
#include "core/common/CallSiteHook.h"

namespace f4cf::main_hook
{
    namespace internal
    {
        // Redirect a call inside the game's main loop, whose site the runtime gives (GameRuntime::frameCall), to run
        // the mod's frame before the call it replaces.
        using HookFunc = void (*)(uint64_t rcx);
        inline std::uintptr_t _hookFuncCallSite = 0;
        inline HookFunc _hookFuncOriginal = nullptr;
        // set by the mod's first frame through the hook; game thread only
        inline bool _frameRan = false;

        /**
         * Hook handler inside game frame update tick.
         */
        inline void onGameFrameUpdateHook(const std::uint64_t rcx)
        {
            _frameRan = true;
            ModBase::get().onFrameUpdateSafe();
            _hookFuncOriginal(rcx);
        }
    }

    /**
     * Hook into the main game loop by overriding a function call inside it, chained onto another mod's hook of the same
     * call (common::writeCallHook). A call that is neither the game's nor another mod's hook, as in a runtime whose code
     * differs, gets no frame: it is logged, and the game is left alone. Returns whether it is installed.
     */
    inline bool hook()
    {
        const auto call = GameRuntime::get().frameCall();
        const auto original = common::writeCallHook(call.site, call.callee, reinterpret_cast<std::uintptr_t>(&internal::onGameFrameUpdateHook), "Main loop hook");
        if (!original) {
            logger::error("Main loop hook: not installed, so the mod gets no frame update");
            return false;
        }
        internal::_hookFuncCallSite = call.site;
        internal::_hookFuncOriginal = reinterpret_cast<internal::HookFunc>(original); // NOLINT(performance-no-int-to-ptr)
        return true;
    }

    /**
     * Log an error when the mod's frame has not run once since the hook was installed: another mod wrote the same call
     * after this one without calling on to it, so onFrameUpdate never runs. Another mod's hook there that calls on, as
     * every framework mod's does, runs it and logs nothing. Called at a session load, which frames at the main menu
     * come before.
     */
    inline void checkFrameRan()
    {
        if (internal::_hookFuncCallSite && !internal::_frameRan) {
            logger::error(
                "Main loop hook: the mod's frame never ran, so another mod's hook of the call at 0x{:X} replaced this one "
                "without calling on to it: onFrameUpdate does not run",
                internal::_hookFuncCallSite);
        }
    }
}
