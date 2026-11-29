#include "core/game/Console.h"

#include <array>

#include "core/common/CallSiteHook.h"

// VR's side of the console capture: the call in ConsoleLog::Print that hands each line to AddString, redirected.
namespace f4cf::game::console::internal
{
    namespace
    {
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
        if (const auto log = RE::ConsoleLog::GetSingleton(); log && !log->buffer.empty()) {
            addPrinted(std::string_view(log->buffer));
        }

        const auto& site = RE::VRHookSites::ConsolePrintAddString;
        s_original = reinterpret_cast<AddStringFn>(
            common::writeCallHook(site.address(), site.callee(), reinterpret_cast<std::uintptr_t>(&hookedAddString), "Console capture", ADD_STRING_PROLOGUE));
        return s_original != nullptr;
    }
}
