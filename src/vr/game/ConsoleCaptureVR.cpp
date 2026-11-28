#include "core/game/Console.h"

#include <array>
#include <cstring>

#include "vr/render/CallSiteHook.h"

// VR's side of the console capture: the call in ConsoleLog::Print that hands each line to AddString, redirected.
namespace f4cf::game::console::internal
{
    namespace
    {
        constexpr std::size_t CALL_REL32_LENGTH = 5;
        constexpr std::size_t TRAMPOLINE_JUMP_SIZE = 14;

        // ConsoleLog::AddString's first instructions on Fallout 4 VR 1.2.72 (push r15; sub rsp, 30h; mov [rsp+40h], rbx),
        // which prove the build and the function address before the call to it is redirected
        constexpr std::array<std::uint8_t, 11> ADD_STRING_PROLOGUE{ 0x41, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x89, 0x5C, 0x24, 0x40 };

        using AddStringFn = void (*)(RE::ConsoleLog*, const char*);
        AddStringFn s_original = nullptr;

        /**
         * Every line the console prints passes here, on whatever thread prints it: kept, then handed on to AddString, or
         * to the hook another plugin put on this call before. Nothing may throw into the game.
         */
        void hookedAddString(RE::ConsoleLog* log, const char* text)
        {
            if (text) {
                try {
                    addPrinted(text);
                } catch (...) {
                    // a line lost is better than an exception through the engine
                }
            }
            s_original(log, text);
        }
    }

    /**
     * The call in ConsoleLog::Print that hands each line to AddString is redirected through the mod's trampoline, chained
     * onto another plugin's hook of the same call. The lines waiting in the console's buffer come first: before the
     * Console menu is first made, that is all the game printed, as the menu empties the buffer as it takes lines.
     */
    bool installCapture()
    {
        const auto& site = RE::VRHookSites::ConsolePrintAddString;
        const auto addString = site.callee();
        if (std::memcmp(reinterpret_cast<const void*>(addString), ADD_STRING_PROLOGUE.data(), ADD_STRING_PROLOGUE.size()) != 0) {
            logger::warn("console capture not installed: ConsoleLog::AddString does not start with the expected instructions");
            return false;
        }
        const auto callSite = render::internal::inspectCallSite(site.address(), addString, "console capture");
        if (callSite.state == render::internal::CallSiteState::Invalid) {
            return false;
        }
        auto& trampoline = F4SE::GetTrampoline();
        if (trampoline.free_size() < TRAMPOLINE_JUMP_SIZE) {
            logger::error("console capture not installed: {} bytes of trampoline are free, it needs {}; allocate more in ModBase::Settings",
                trampoline.free_size(),
                TRAMPOLINE_JUMP_SIZE);
            return false;
        }

        if (const auto log = RE::ConsoleLog::GetSingleton(); log && !log->buffer.empty()) {
            addPrinted(std::string_view(log->buffer));
        }

        // write_call hands back where the call pointed: AddString, or the hook already there, which calls through to it
        s_original = reinterpret_cast<AddStringFn>(trampoline.write_call<CALL_REL32_LENGTH>(site.address(), reinterpret_cast<std::uintptr_t>(&hookedAddString)));
        if (!s_original) {
            logger::warn("console capture not installed: the trampoline write returned no original");
            return false;
        }
        if (callSite.state == render::internal::CallSiteState::AlreadyHooked) {
            logger::info("Console capture installed, chained onto {}", render::internal::describeHookOwner(callSite.target));
        } else {
            logger::info("Console capture installed");
        }
        return true;
    }
}
