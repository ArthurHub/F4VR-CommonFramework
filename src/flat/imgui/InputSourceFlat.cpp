#include "core/imgui/InputSource.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <format>
#include <string>
#include <vector>

#include <imgui.h>

#include <windows.h>

#include <imm.h>

#include "CanvasWindow.h"
#include "GamepadCursor.h"
#include "ImGuiCursorLogic.h"
#include "core/ModBase.h"
#include "core/imgui/ImGuiCanvas.h"
#include "core/imgui/ImGuiWindowKeys.h"
#include "flat/game/GameInput.h"
#include "flat/game/HiddenMenu.h"

// Flat's side of the input source, built for flat only: the game's cursor, the mouse buttons and wheel from the game's
// input queue, the gamepad moving the cursor, clicking and scrolling, and a menu of the framework's own that shows the
// cursor while a canvas takes input. VR's is InputSourceVR.cpp.
namespace f4cf::imgui::internal
{
    namespace
    {
        using game::GameInput;

        // the mouse buttons ImGui is given: left, right and middle
        constexpr int MOUSE_BUTTONS = 3;

        // ImGui's gamepad key of each gamepad button, by its place in F4SE's order (GameInput::GAMEPAD_BUTTON_OFFSET)
        constexpr std::array<ImGuiKey, GameInput::GAMEPAD_BUTTONS> GAMEPAD_KEYS{ ImGuiKey_GamepadDpadUp,
            ImGuiKey_GamepadDpadDown,
            ImGuiKey_GamepadDpadLeft,
            ImGuiKey_GamepadDpadRight,
            ImGuiKey_GamepadStart,
            ImGuiKey_GamepadBack,
            ImGuiKey_GamepadL3,
            ImGuiKey_GamepadR3,
            ImGuiKey_GamepadL1,
            ImGuiKey_GamepadR1,
            ImGuiKey_GamepadFaceDown,
            ImGuiKey_GamepadFaceRight,
            ImGuiKey_GamepadFaceLeft,
            ImGuiKey_GamepadFaceUp,
            ImGuiKey_GamepadL2,
            ImGuiKey_GamepadR2 };

        /**
         * A gamepad button that is a mouse button too, by its F4SE code.
         */
        struct PadMouseButton
        {
            std::uint32_t keyCode = 0;
            int button = 0;
        };

        // A and RT are the left button, X the right one
        constexpr std::array PAD_MOUSE_BUTTONS{ PadMouseButton{ .keyCode = GameInput::GAMEPAD_A, .button = 0 },
            PadMouseButton{ .keyCode = GameInput::GAMEPAD_RT, .button = 0 },
            PadMouseButton{ .keyCode = GameInput::GAMEPAD_X, .button = 1 } };

        // The input menu's depth: the main menu's and the loading screen's, so above the main menu and the pause menu,
        // which were open first, and under a message box and the console. It is not opened under a loading screen.
        constexpr auto INPUT_MENU_DEPTH = RE::UI_DEPTH_PRIORITY::kLoadingMenu;

        // the bar of the button hints under a menu, which has the cursor while that menu has: it is not a menu above
        constexpr std::string_view BUTTON_BAR_MENU = "ButtonBarMenu";

        // the menus a panel opens over, from their entries, which keep no input from it while it is open
        constexpr std::array<std::string_view, 2> MENUS_UNDER_PANEL{ "PauseMenu", "MainMenu" };

        // the start of a framework menu's name, as another mod's input menu
        constexpr std::string_view FRAMEWORK_MENU_PREFIX = "F4CF_";

        /**
         * The input menu: open while an interactive canvas is shown, so the game shows its cursor and keeps the controls
         * from the player, without pausing. Above the main menu and the pause menu, which stay under it when the panel
         * opens over them, and under a message box and the console. It allows saving: the game drops a save asked for
         * while a menu without the flag is open, as a panel's Save is.
         */
        class InputMenu final : public game::HiddenMenu
        {
        public:
            explicit InputMenu(const std::string& name)
                : HiddenMenu(name)
            {
                depthPriority = INPUT_MENU_DEPTH;
                menuFlags.set(RE::UI_MENU_FLAGS::kUsesCursor,
                    RE::UI_MENU_FLAGS::kAssignCursorToRenderer,
                    RE::UI_MENU_FLAGS::kModal,
                    RE::UI_MENU_FLAGS::kAllowSaving,
                    RE::UI_MENU_FLAGS::kAdvancesUnderPauseMenu,
                    RE::UI_MENU_FLAGS::kRendersUnderPauseMenu);
                inputContext = RE::UserEvents::INPUT_CONTEXT_ID::kCursor;
            }

            static RE::IMenu* create(const RE::UIMessage&);

            void OnRemovedFromMenuStack() override;
        };

        /**
         * The input menu as the input source keeps it: registered when it is first wanted, and opened and closed as the
         * canvases want it. Game thread.
         */
        class InputMenuState
        {
        public:
            static InputMenuState& get()
            {
                static InputMenuState instance;
                return instance;
            }

            /**
             * Open the menu while it is wanted and close it when it is not, each asked once. A menu the game closed, as a
             * loading screen does, is asked for again.
             */
            void want(const bool wanted)
            {
                if (wanted && !(_registered ? _usable : registerMenu())) {
                    return;
                }
                if (wanted && !_requested) {
                    game::showMenu(_name);
                    _requested = true;
                } else if (!wanted && _requested) {
                    game::hideMenu(_name);
                    _requested = false;
                }
            }

            /**
             * Why the canvases take no input now, for the log: the menu is not open, or a menu that takes input is above it,
             * by its name. Empty while they take it.
             */
            std::string noInputReason() const
            {
                const auto* ui = RE::UI::GetSingleton();
                if (!_requested || !ui) {
                    return "the input menu is not open";
                }
                const auto ours = ui->GetMenu(RE::BSFixedString(_name));
                if (!ours || !ours->OnStack()) {
                    return "the input menu is not open yet";
                }
                const auto taking = menuTakingInput();
                return taking.empty() ? std::string() : std::format("{} takes the input", taking);
            }

            /**
             * The menu that takes the input from the input menu, by its name: any open menu that takes input, at any depth,
             * as a message box, DearModdingUI's menu or the stub menu of Fusion, whose overlay draws over every menu. Not
             * the pause menu and the main menu, which a panel opens over, nor another framework mod's input menu under this
             * one, whose panel steps aside for it. Empty with none, and while the input menu is not open.
             */
            std::string menuTakingInput() const
            {
                const auto* ui = RE::UI::GetSingleton();
                if (!_requested || !ui) {
                    return {};
                }
                const auto ours = ui->GetMenu(RE::BSFixedString(_name));
                if (!ours || !ours->OnStack()) {
                    return {};
                }
                bool oursSeen = false;
                for (const auto& menu : ui->menuStack) {
                    if (menu.get() == ours.get()) {
                        oursSeen = true;
                        continue;
                    }
                    if (!menu || !takesInput(*menu)) {
                        continue;
                    }
                    const std::string_view name = menu->menuName.c_str();
                    if (std::ranges::find(MENUS_UNDER_PANEL, name) != MENUS_UNDER_PANEL.end() || (name.starts_with(FRAMEWORK_MENU_PREFIX) && !oursSeen)) {
                        continue;
                    }
                    return std::string(name);
                }
                return {};
            }

            void onRemoved()
            {
                _requested = false;
            }

            const std::string& name() const
            {
                return _name;
            }

        private:
            InputMenuState() = default;

            /**
             * Register the menu as F4CF_<mod name>_Input. A name another menu holds is left to it, and the canvases take no
             * input; it is tried once.
             */
            bool registerMenu()
            {
                if (!RE::UI::GetSingleton()) {
                    return false;
                }
                _registered = true;
                _name = std::format("F4CF_{}_Input", ModBase::tryGet() ? ModBase::tryGet()->getName() : std::string("F4CF"));
                _usable = game::registerHiddenMenu(_name, &InputMenu::create);
                if (!_usable) {
                    logger::error("The canvases take no input on flat: menu {} is not ours", _name);
                }
                return _usable;
            }

            /**
             * A menu that takes input: with the cursor, modal or pausing, but the game's cursor itself and the bar of the
             * button hints.
             */
            static bool takesInput(const RE::IMenu& menu)
            {
                return menu.depthPriority.get() != RE::UI_DEPTH_PRIORITY::kCursor && std::string_view(menu.menuName.c_str()) != BUTTON_BAR_MENU &&
                       menu.menuFlags.any(RE::UI_MENU_FLAGS::kUsesCursor, RE::UI_MENU_FLAGS::kModal, RE::UI_MENU_FLAGS::kPausesGame);
            }

            std::string _name;
            bool _registered = false;
            bool _usable = false;
            // shown is asked for, and not closed since
            bool _requested = false;
        };

        RE::IMenu* InputMenu::create(const RE::UIMessage&)
        {
            return new InputMenu(InputMenuState::get().name());
        }

        /**
         * The game closed it, as a loading screen does: it is asked for again while it is wanted.
         */
        void InputMenu::OnRemovedFromMenuStack()
        {
            IMenu::OnRemovedFromMenuStack();
            InputMenuState::get().onRemoved();
        }

        /**
         * The cursor and the mouse buttons as ImGui is given them. A press stays on the canvas it began on until every
         * button is up, as ImGui holds a drag there; a button's going down and up are given in separate frames.
         */
        class CursorInput
        {
        public:
            static CursorInput& get()
            {
                static CursorInput instance;
                return instance;
            }

            /**
             * Give ImGui the cursor on the canvas under it, the mouse buttons that went down or up, and the wheel. The
             * gamepad's right stick moves the cursor, its left one turns the wheel, its buttons are ImGui's gamepad keys,
             * and its A and RT are the left button too, down while either is, and X the right one. While the canvases
             * take no input, the cursor is on none and every button is up.
             */
            void update(const std::vector<PointerTarget>& targets, const bool takesInput, const float deltaSeconds)
            {
                if (!takesInput) {
                    release();
                    return;
                }
                auto& io = ImGui::GetIO();
                auto* const cursor = RE::MenuCursor::GetSingleton();
                moveByStick(cursor, deltaSeconds);
                const auto leftStick = GameInput::get().thumbstick(true);
                _wheel += wheelFromStick(leftStick.x, leftStick.y, deltaSeconds, _gamepad.scrollSpeed);

                for (const auto& edge : GameInput::get().edges()) {
                    if (edge.keyCode == GameInput::WHEEL_UP || edge.keyCode == GameInput::WHEEL_DOWN) {
                        _wheel += edge.down ? (edge.keyCode == GameInput::WHEEL_UP ? 1.0f : -1.0f) : 0.0f;
                    } else if (edge.keyCode >= GameInput::MOUSE_BUTTON_OFFSET && edge.keyCode < GameInput::MOUSE_BUTTON_OFFSET + MOUSE_BUTTONS) {
                        _pendingEdges.push_back({ .button = static_cast<int>(edge.keyCode - GameInput::MOUSE_BUTTON_OFFSET), .down = edge.down });
                    } else if (edge.keyCode >= GameInput::GAMEPAD_BUTTON_OFFSET && edge.keyCode < GameInput::GAMEPAD_BUTTON_OFFSET + GameInput::GAMEPAD_BUTTONS) {
                        padButton(edge.keyCode - GameInput::GAMEPAD_BUTTON_OFFSET, edge.down);
                    }
                }

                const float x = cursor ? static_cast<float>(cursor->cursorPosX) : -FLT_MAX;
                const float y = cursor ? static_cast<float>(cursor->cursorPosY) : -FLT_MAX;
                const PointerTarget* on = canvasAt(targets, x, y);
                if (on) {
                    // the canvas's layout pixels, from the screen's: a canvas drawn at a scale is that much larger
                    const float screenWidth = on->topRight.x - on->topLeft.x;
                    const float toLayout = screenWidth > 0.0f ? static_cast<float>(on->canvas->pixelWidth()) / screenWidth : 1.0f;
                    io.AddMousePosEvent(on->displayX + (x - on->topLeft.x) * toLayout, on->displayY + (y - on->topLeft.y) * toLayout);
                } else {
                    io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
                }

                // one edge of each button a frame: ImGui takes the whole of a frame's events at once, so a press and its
                // release in one frame would be no click
                std::array<bool, MOUSE_BUTTONS> given{};
                std::erase_if(_pendingEdges, [&](const ButtonEdge& edge) {
                    if (given[edge.button]) {
                        return false;
                    }
                    given[edge.button] = true;
                    _down[edge.button] = edge.down;
                    io.AddMouseButtonEvent(edge.button, edge.down);
                    return true;
                });
                std::uint16_t keysGiven = 0;
                std::erase_if(_pendingKeys, [&](const KeyEdge& edge) {
                    const auto bit = padBit(edge.index);
                    if ((keysGiven & bit) != 0) {
                        return false;
                    }
                    keysGiven |= bit;
                    _padKeysDown = edge.down ? (_padKeysDown | bit) : (_padKeysDown & ~bit);
                    io.AddKeyEvent(GAMEPAD_KEYS[edge.index], edge.down);
                    return true;
                });
                if (!common::fEqual(_wheel, 0.0f)) {
                    io.AddMouseWheelEvent(0.0f, _wheel);
                    _wheel = 0.0f;
                }
                _pressCanvas = anyDown() ? (_pressCanvas ? _pressCanvas : on ? on->canvas : nullptr) : nullptr;
            }

            /**
             * Every button is up, and the cursor on no canvas: the canvases stopped taking input, or the window lost focus.
             */
            void release()
            {
                _pendingEdges.clear();
                _pendingKeys.clear();
                _wheel = 0.0f;
                _pressCanvas = nullptr;
                auto* io = ImGui::GetCurrentContext() ? &ImGui::GetIO() : nullptr;
                for (std::uint32_t index = 0; index < GameInput::GAMEPAD_BUTTONS; ++index) {
                    if ((_padKeysDown & padBit(index)) != 0 && io) {
                        io->AddKeyEvent(GAMEPAD_KEYS[index], false);
                    }
                }
                _padHeld = 0;
                _padKeysDown = 0;
                for (int button = 0; button < MOUSE_BUTTONS; ++button) {
                    if (_down[button] && io) {
                        io->AddMouseButtonEvent(button, false);
                    }
                    _down[button] = false;
                }
                if (_onCanvas && io) {
                    io->AddMousePosEvent(-FLT_MAX, -FLT_MAX);
                }
                _onCanvas = false;
            }

            /**
             * Whether the cursor is on a canvas that takes the input.
             */
            bool isOnCanvas() const
            {
                return _onCanvas;
            }

            void setGamepad(const GamepadCursor& gamepad)
            {
                _gamepad = gamepad;
            }

            void onCanvasRemoved(const Canvas* canvas)
            {
                if (_pressCanvas == canvas) {
                    _pressCanvas = nullptr;
                }
            }

        private:
            struct ButtonEdge
            {
                int button = 0;
                bool down = false;
            };

            /**
             * A gamepad button, by its place in F4SE's order, going down or up, for ImGui's key of it.
             */
            struct KeyEdge
            {
                std::uint32_t index = 0;
                bool down = false;
            };

            CursorInput() = default;

            static constexpr std::uint16_t padBit(const std::uint32_t index)
            {
                return static_cast<std::uint16_t>(1u << index);
            }

            /**
             * Whether the gamepad's buttons held, as bits of their places, hold a mouse button down.
             */
            static bool padHoldsMouseButton(const std::uint16_t held, const int button)
            {
                return std::ranges::any_of(PAD_MOUSE_BUTTONS, [&](const PadMouseButton& pad) {
                    return pad.button == button && (held & padBit(pad.keyCode - GameInput::GAMEPAD_BUTTON_OFFSET)) != 0;
                });
            }

            /**
             * A gamepad button, by its place in F4SE's order, went down or up: ImGui's key of it does, one edge a frame as
             * a mouse button's, and a mouse button it is goes down with the first of its gamepad buttons and up with the
             * last, so letting go of A while RT is held does not end a drag.
             */
            void padButton(const std::uint32_t index, const bool down)
            {
                const auto before = _padHeld;
                _padHeld = down ? (_padHeld | padBit(index)) : (_padHeld & ~padBit(index));
                if (before == _padHeld) {
                    return;
                }
                _pendingKeys.push_back({ .index = index, .down = down });
                for (int button = 0; button < MOUSE_BUTTONS; ++button) {
                    if (padHoldsMouseButton(before, button) != padHoldsMouseButton(_padHeld, button)) {
                        _pendingEdges.push_back({ .button = button, .down = down });
                    }
                }
            }

            /**
             * Move the game's cursor by the gamepad's right stick, as the mouse does. The place is kept to a fraction of a pixel, as a slow
             * push moves less than one a frame, and follows the cursor once the mouse moved it.
             */
            void moveByStick(RE::MenuCursor* cursor, const float deltaSeconds)
            {
                const auto push = GameInput::get().thumbstick(false);
                if (!cursor || cursor->maxCursorX <= cursor->minCursorX || cursor->maxCursorY <= cursor->minCursorY) {
                    return;
                }
                if (std::lround(_stickCursor.x) != cursor->cursorPosX || std::lround(_stickCursor.y) != cursor->cursorPosY) {
                    _stickCursor = { .x = static_cast<float>(cursor->cursorPosX), .y = static_cast<float>(cursor->cursorPosY) };
                }
                const ScreenRect bounds{ .left = static_cast<float>(cursor->minCursorX),
                    .top = static_cast<float>(cursor->minCursorY),
                    .width = static_cast<float>(cursor->maxCursorX - cursor->minCursorX),
                    .height = static_cast<float>(cursor->maxCursorY - cursor->minCursorY) };
                _stickCursor = cursorFromStick(_stickCursor, push.x, push.y, deltaSeconds, bounds, _gamepad.cursorSpeed);
                const auto x = static_cast<std::int32_t>(std::lround(_stickCursor.x));
                const auto y = static_cast<std::int32_t>(std::lround(_stickCursor.y));
                if (x != cursor->cursorPosX || y != cursor->cursorPosY) {
                    cursor->SetCursorPos(x, y);
                }
            }

            /**
             * The canvas the cursor is on, of the interactive ones shown: the one a press began on while a button is held,
             * wherever the cursor is, else the one under it. The keyboard's own canvas is VR's, so a canvas of the own
             * context is not one.
             */
            const PointerTarget* canvasAt(const std::vector<PointerTarget>& targets, const float x, const float y)
            {
                const PointerTarget* on = nullptr;
                if (_pressCanvas) {
                    for (const auto& target : targets) {
                        if (target.canvas == _pressCanvas) {
                            on = &target;
                        }
                    }
                }
                if (!on) {
                    std::vector<const PointerTarget*> candidates;
                    std::vector<ScreenRect> rects;
                    for (const auto& target : targets) {
                        if (!target.ownContext) {
                            candidates.push_back(&target);
                            rects.push_back({ .left = target.topLeft.x,
                                .top = target.topLeft.y,
                                .width = target.topRight.x - target.topLeft.x,
                                .height = target.bottomLeft.y - target.topLeft.y });
                        }
                    }
                    if (const auto hit = canvasUnderCursor(rects, x, y)) {
                        on = candidates[hit->index];
                    }
                }
                _onCanvas = on != nullptr;
                return on;
            }

            bool anyDown() const
            {
                return _down[0] || _down[1] || _down[2];
            }

            std::array<bool, MOUSE_BUTTONS> _down{};
            std::vector<ButtonEdge> _pendingEdges;
            float _wheel = 0.0f;
            const Canvas* _pressCanvas = nullptr;
            bool _onCanvas = false;
            // where the right stick has put the cursor, to a fraction of a pixel
            ScreenPoint _stickCursor;
            GamepadCursor _gamepad;
            // the gamepad's buttons held, and those ImGui has down, as bits of their places in F4SE's order
            std::uint16_t _padHeld = 0;
            std::uint16_t _padKeysDown = 0;
            std::vector<KeyEdge> _pendingKeys;
        };

        /**
         * Where the IME shows what it composes and its candidates: at the text field ImGui types in, put from ImGui's
         * display back on the game window by the canvas it is on, as the cursor is put the other way. ImGui's own way
         * would use its display's pixels as the window's, which a canvas on the screen is not.
         */
        class ImePlacement
        {
        public:
            static ImePlacement& get()
            {
                static ImePlacement instance;
                return instance;
            }

            /**
             * The canvases of this frame, in ImGui's display and on the screen, which the IME's place is read from.
             */
            void update(const std::vector<PointerTarget>& targets)
            {
                _canvases.clear();
                for (const auto& target : targets) {
                    const float screenWidth = target.topRight.x - target.topLeft.x;
                    if (!target.canvas || screenWidth <= 0.0f || target.canvas->pixelWidth() <= 0) {
                        continue;
                    }
                    _canvases.push_back({ .displayX = target.displayX,
                        .displayY = target.displayY,
                        .width = static_cast<float>(target.canvas->pixelWidth()),
                        .height = static_cast<float>(target.canvas->pixelHeight()),
                        .screenX = target.topLeft.x,
                        .screenY = target.topLeft.y,
                        .toScreen = screenWidth / static_cast<float>(target.canvas->pixelWidth()) });
                }
            }

            /**
             * ImGui's Platform_SetImeDataFn: the IME's composition and candidate windows at the field's place on the
             * game window. A place on no canvas leaves them where the IME has them.
             */
            static void setImeData(ImGuiContext*, ImGuiViewport* viewport, ImGuiPlatformImeData* data)
            {
                const auto window = static_cast<HWND>(viewport->PlatformHandleRaw);
                if (!window || !data->WantVisible) {
                    return;
                }
                for (const auto& canvas : get()._canvases) {
                    const float x = data->InputPos.x - canvas.displayX;
                    const float y = data->InputPos.y - canvas.displayY;
                    if (x < 0.0f || y < 0.0f || x > canvas.width || y > canvas.height) {
                        continue;
                    }
                    const POINT at{ static_cast<LONG>(canvas.screenX + x * canvas.toScreen), static_cast<LONG>(canvas.screenY + y * canvas.toScreen) };
                    if (const HIMC context = ImmGetContext(window)) {
                        COMPOSITIONFORM composition{ .dwStyle = CFS_FORCE_POSITION, .ptCurrentPos = at, .rcArea = {} };
                        ImmSetCompositionWindow(context, &composition);
                        CANDIDATEFORM candidates{ .dwIndex = 0, .dwStyle = CFS_CANDIDATEPOS, .ptCurrentPos = at, .rcArea = {} };
                        ImmSetCandidateWindow(context, &candidates);
                        ImmReleaseContext(window, context);
                    }
                    return;
                }
            }

        private:
            /**
             * A canvas's rectangle in ImGui's display, and the screen's place of its top left and pixels per layout pixel.
             */
            struct CanvasOnScreen
            {
                float displayX = 0.0f;
                float displayY = 0.0f;
                float width = 0.0f;
                float height = 0.0f;
                float screenX = 0.0f;
                float screenY = 0.0f;
                float toScreen = 1.0f;
            };

            std::vector<CanvasOnScreen> _canvases;
        };
    }

    /**
     * Once the ImGui context is ready: the keys of the game's window, found by Main::hwnd, the gamepad's buttons as
     * ImGui's keys, which it clears without the backend's gamepad flag, and the IME's windows put at the field ImGui types
     * in. ImGui's gamepad navigation stays off.
     */
    void InputSource::install()
    {
        ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_HasGamepad;
        const auto* main = RE::Main::GetSingleton();
        WindowKeys::get().install(main ? reinterpret_cast<HWND>(main->hwnd) : nullptr);
        ImGui::GetPlatformIO().Platform_SetImeDataFn = &ImePlacement::setImeData;
    }

    /**
     * Before each ImGui frame of the main context: the input menu is open while an interactive canvas is shown, and while
     * it is open with no menu that takes input above it, the canvases take the input. The game's queue is stopped and the
     * window's keys reach ImGui from then on, and the cursor and the mouse are given to ImGui.
     */
    void InputSource::update(const std::vector<PointerTarget>& targets, const float deltaSeconds)
    {
        // Not under a loading screen, which closes every menu: the input menu would show the cursor over it, and the
        // canvases with it.
        static const RE::BSFixedString loadingMenu{ RE::LoadingMenu::MENU_NAME };
        const auto* ui = RE::UI::GetSingleton();
        const bool loading = ui && ui->GetMenuOpen(loadingMenu);
        auto& menu = InputMenuState::get();
        menu.want(!targets.empty() && !loading);

        const std::string reason = targets.empty() ? std::string() : loading ? std::string("a loading screen is up") : menu.noInputReason();
        const bool takesInput = !targets.empty() && reason.empty();
        static std::string s_loggedReason = "none";
        if (!targets.empty() && reason != s_loggedReason) {
            s_loggedReason = reason;
            if (reason.empty()) {
                logger::info("The canvases take the input");
            } else {
                logger::info("The canvases take no input: {}", reason);
            }
        }
        GameInput::get().setStopping(takesInput);
        // Escape is the mod's Back, read from the queue
        WindowKeys::get().setTakingKeys(takesInput, false);
        CursorInput::get().update(targets, takesInput, deltaSeconds);
        ImePlacement::get().update(targets);
    }

    void InputSource::setWanted(bool)
    {}

    void InputSource::afterFrame()
    {}

    void InputSource::onCanvasRemoved(const Canvas* canvas)
    {
        CursorInput::get().onCanvasRemoved(canvas);
        forgetWindow(canvas);
    }

    /**
     * The window lost focus: every mouse button is let go of, as its release goes to the window that has it.
     */
    void InputSource::onFocusLost()
    {
        CursorInput::get().release();
    }

    void InputSource::applyTheme(const Theme&)
    {}

    /**
     * How far the gamepad's left stick is pushed to a side, which steps the slider or the choice under the cursor, as VR's
     * thumbstick does. None while the cursor is on no canvas, and none for a push that is more up or down, which scrolls.
     */
    float InputSource::thumbstickSide() const
    {
        if (!CursorInput::get().isOnCanvas()) {
            return 0.0f;
        }
        const auto push = GameInput::get().thumbstick(true);
        return std::abs(push.x) > std::abs(push.y) ? push.x : 0.0f;
    }

    /**
     * The menu that took the input from the canvases, by its name, as a message box, DearModdingUI's, Fusion's or another
     * framework mod's input menu above this one. Empty while they take it, and while no interactive canvas is shown.
     */
    std::string InputSource::menuTakingInput() const
    {
        return InputMenuState::get().menuTakingInput();
    }

    /**
     * Whether the menu, by its name, keeps the input from the canvases while it is open: any but another framework mod's
     * input menu (an `F4CF_` name), which an input menu opened again is above, as it is at the same depth.
     */
    bool InputSource::menuKeepsInput(const std::string& menuName) const
    {
        const auto* ui = RE::UI::GetSingleton();
        return ui && !menuName.starts_with(FRAMEWORK_MENU_PREFIX) && ui->GetMenuOpen(RE::BSFixedString(menuName));
    }
}

namespace f4cf::imgui
{
    /**
     * How fast the gamepad's sticks move the cursor and scroll, from the next frame. Game thread.
     */
    void setGamepadCursor(const GamepadCursor& gamepad)
    {
        internal::CursorInput::get().setGamepad(gamepad);
    }
}
