#pragma once

#include "GameRuntime.h"
#include "ModBase.h"

namespace f4cf::main_hook
{
    namespace internal
    {
        // Redirect a call inside the game's main loop, whose site the runtime gives (GameRuntime::frameCallSite), to run
        // the mod's frame before the call it replaces.
        using HookFunc = void (*)(uint64_t rcx);
        inline std::uintptr_t _hookFuncCallSite = 0;
        inline HookFunc _hookFuncOriginal = nullptr;
        // set by the mod's first frame through the hook; game thread only
        inline bool _frameRan = false;

        /**
         * Read the destination of a CALL at address
         */
        static std::uintptr_t getCallTarget(const std::uintptr_t address)
        {
            const std::int32_t rel = *reinterpret_cast<std::int32_t*>(address + 1); // NOLINT(performance-no-int-to-ptr)
            return address + 5 + rel;
        }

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
     * Hook into the main game loop by overriding a function call inside it. A runtime that gives no site, as one whose
     * call is not what the game has there, gets no frame: it is logged, and the game is left alone.
     */
    inline void hook()
    {
        internal::_hookFuncCallSite = GameRuntime::get().frameCallSite();
        if (!internal::_hookFuncCallSite) {
            logger::error("Main loop hook: the game's call is not at its place, so the mod gets no frame update");
            return;
        }
        logger::info("Hook into main loop at (0x{:X})...", internal::_hookFuncCallSite);
        auto& trampoline = F4SE::GetTrampoline();
        const auto hookFuncOriginal = trampoline.write_call<5>(internal::_hookFuncCallSite, &internal::onGameFrameUpdateHook);

        logger::info("Hook into main loop successful, original: (0x{:X}), new: (0x{:X})", hookFuncOriginal, internal::getCallTarget(internal::_hookFuncCallSite));
        internal::_hookFuncOriginal = reinterpret_cast<internal::HookFunc>(hookFuncOriginal); // NOLINT(performance-no-int-to-ptr)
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
