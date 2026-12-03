#include "Console.h"

#include <atomic>
#include <mutex>

#include <windows.h>

namespace f4cf::game::console
{
    namespace
    {
        ConsoleLines s_lines;
        std::atomic_bool s_installed = false;
        std::atomic_bool s_installFailed = false;

        /**
         * Text from one code page in another, through UTF-16; ASCII as it is. The console's text is in the game's ANSI
         * code page, and the framework's text is UTF-8.
         */
        std::string convert(const std::string_view text, const UINT from, const UINT to)
        {
            if (std::ranges::all_of(text, [](const char c) {
                    return static_cast<unsigned char>(c) < 0x80;
                })) {
                return std::string(text);
            }
            const int wideLength = MultiByteToWideChar(from, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
            if (wideLength <= 0) {
                return std::string(text);
            }
            std::wstring wide(static_cast<std::size_t>(wideLength), L'\0');
            MultiByteToWideChar(from, 0, text.data(), static_cast<int>(text.size()), wide.data(), wideLength);
            const int length = WideCharToMultiByte(to, 0, wide.data(), wideLength, nullptr, 0, nullptr, nullptr);
            if (length <= 0) {
                return std::string(text);
            }
            std::string converted(static_cast<std::size_t>(length), '\0');
            WideCharToMultiByte(to, 0, wide.data(), wideLength, converted.data(), length, nullptr, nullptr);
            return converted;
        }
    }

    /**
     * Starts copying the console's output, once: the runtime's side installs the copy (internal::installCapture). Game
     * thread. Returns whether output is captured; a failed install is logged once and not tried again.
     */
    bool startCapture()
    {
        if (s_installed.load(std::memory_order_acquire)) {
            return true;
        }
        if (s_installFailed.load(std::memory_order_acquire)) {
            return false;
        }

        static std::mutex installMutex;
        std::scoped_lock lock(installMutex);
        if (s_installed.load(std::memory_order_acquire)) {
            return true;
        }
        const bool installed = internal::installCapture();
        s_installFailed.store(!installed, std::memory_order_release);
        s_installed.store(installed, std::memory_order_release);
        return installed;
    }

    /**
     * Whether the console's output is copied. Any thread.
     */
    bool isCapturing()
    {
        return s_installed.load(std::memory_order_acquire);
    }

    /**
     * The lines the console printed since capture started, and those waiting in its buffer then. Any thread.
     */
    const ConsoleLines& lines()
    {
        return s_lines;
    }

    /**
     * Gives a console command, in UTF-8, to the game as typed into the console, after starting the capture. The game
     * prints it at once and runs it on a later frame, against the console's selected reference, so what it prints comes
     * later, in lines(). Returns the number of the last line before it, which its lines come after. Game thread.
     */
    std::uint64_t executeCommand(const std::string_view command)
    {
        startCapture();
        const auto before = s_lines.lastNumber();
        RE::Console::ExecuteCommand(convert(command, CP_UTF8, CP_ACP).c_str());
        return before;
    }

    /**
     * Keeps text the console printed, in the game's ANSI code page, as UTF-8 lines: the runtime's copy hands each print
     * here, from whatever thread prints it.
     */
    void internal::addPrinted(const std::string_view gameText)
    {
        s_lines.add(convert(gameText, CP_ACP, CP_UTF8));
    }
}
