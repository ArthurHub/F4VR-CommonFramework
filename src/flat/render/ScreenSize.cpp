#include "ScreenSize.h"

#include <windows.h>

namespace f4cf::render
{
    /**
     * The client area of the game's window, found by Main::hwnd: the screen the game's UI pass draws, in its pixels.
     */
    ScreenSize screenSize()
    {
        const auto* main = RE::Main::GetSingleton();
        RECT client{};
        if (!main || !main->hwnd || !GetClientRect(reinterpret_cast<HWND>(main->hwnd), &client)) {
            return {};
        }
        return { .width = static_cast<int>(client.right - client.left), .height = static_cast<int>(client.bottom - client.top) };
    }
}
