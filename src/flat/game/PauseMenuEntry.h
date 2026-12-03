#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace f4cf::game
{
    /**
     * Flat: the mod's entry in the pause menu's Settings, after the game's categories, which calls the mod when pressed,
     * on the game thread at the start of the next frame. The framework adds it to each pause menu as it opens, grows the
     * list to fit it, and never moves it, so another mod's entry (MCM's, DearModdingUI's, another framework mod's) keeps
     * its place. The title screen gets none.
     *
     *     game::PauseMenuEntry::get().add("MY MOD", [] { openMyMenu(); });
     */
    class PauseMenuEntry
    {
    public:
        static PauseMenuEntry& get()
        {
            static PauseMenuEntry instance;
            return instance;
        }

        bool add(std::string text, std::function<void()> onPress);

        // the entry's `index` in the list, from the mod's name, which tells its press from another entry's
        std::int32_t index() const
        {
            return _index;
        }

    private:
        PauseMenuEntry() = default;

        // the pause menu opening, whose movie is made on each opening
        class OpenSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent& event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override;
        };

        // puts the entry in each frame while it is missing
        class FrameHandler final : public RE::Scaleform::GFx::FunctionHandler
        {
        public:
            void Call(const Params& params) override;
        };

        // tells the entry's press from another entry's
        class PressHandler final : public RE::Scaleform::GFx::FunctionHandler
        {
        public:
            void Call(const Params& params) override;
        };

        void attach();
        static void growToFit(RE::Scaleform::GFx::Movie& movie, RE::Scaleform::GFx::Value& list, std::uint32_t rows);

        std::string _text;
        std::function<void()> _onPress;
        std::int32_t _index = 0;

        OpenSink _openSink;

        // the movies hold these for as long as they live; Scaleform's count of them starts at 1, so it never deletes them
        FrameHandler _frameHandler;
        PressHandler _pressHandler;
    };
}
