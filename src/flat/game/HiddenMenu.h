#pragma once

#include <string>

namespace f4cf::game
{
    /**
     * Flat: a menu of the framework's own that the game keeps as any of its menus, with a movie the game ships loaded and
     * never shown, so it draws nothing of its own. It takes no button event: the game's IMenu takes every one that is not
     * stopped, whatever inputEventHandlingEnabled says, and would swallow the keys of the menu under it. A subclass sets
     * its depth and flags.
     * By default the movie is `CursorMenu.swf`, loaded past F4SE, so no plugin's Scaleform callback sees it. A subclass can
     * have a movie of the game's loaded by the game's own LoadMovie, by its menu's name, which F4SE hooks: the plugins'
     * callbacks run on it as on that menu's movie, as MCM adds `root.mcm` to a `MainMenu.swf`.
     */
    class HiddenMenu : public RE::IMenu
    {
    public:
        bool ShouldHandleEvent(const RE::InputEvent*) override
        {
            return false;
        }

        void AdvanceMovie(float, std::uint64_t) override
        {}

        void PreDisplay() override;

    protected:
        explicit HiddenMenu(const std::string& name);
        HiddenMenu(const std::string& name, const char* gameMovie);
    };

    bool registerHiddenMenu(const std::string& name, RE::UI::Create_t* create);
    void showMenu(const std::string& name);
    void hideMenu(const std::string& name);
}
