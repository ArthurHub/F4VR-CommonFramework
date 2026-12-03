#include "CanvasWindow.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <unordered_map>

#include <imgui.h>

#include "CanvasWindowLogic.h"
#include "core/imgui/InputSource.h"
#include "core/imgui/controls/Controls.h"
#include "flat/render/ScreenSize.h"

namespace f4cf::imgui::internal
{
    namespace
    {
        constexpr float QUARTER_TURN = std::numbers::pi_v<float> * 0.5f;

        /**
         * The game's cursor on the screen, in its pixels.
         */
        ImVec2 cursorOnScreen()
        {
            const auto* cursor = RE::MenuCursor::GetSingleton();
            return cursor ? ImVec2(static_cast<float>(cursor->cursorPosX), static_cast<float>(cursor->cursorPosY)) : ImVec2(0.0f, 0.0f);
        }

        /**
         * The window canvases and the drag of one: one at a time, as the left button holds one. A drag starts in the
         * canvas's ImGui window, after its content, where ImGui knows whether an item took the press, and moves or resizes
         * the canvas in its placement from then until the button is let go. Game thread.
         */
        class WindowDrag
        {
        public:
            static WindowDrag& get()
            {
                static WindowDrag instance;
                return instance;
            }

            void set(const Canvas& canvas, CanvasWindow window)
            {
                _windows[&canvas] = std::move(window);
            }

            void forget(const Canvas* canvas)
            {
                _windows.erase(canvas);
                if (_canvas == canvas) {
                    end();
                }
            }

            /**
             * The window's rectangle this frame: its placement's, or the drag's from where it started, kept at least its
             * least size and wholly on the screen, and its pixel size from it at the placement's scale. A drag let go in
             * the last frame is handed to the mod here, outside the ImGui frame, with the rectangle it was drawn at.
             */
            void place(Canvas& canvas, CanvasPlacement& placement)
            {
                const auto found = _windows.find(&canvas);
                if (found == _windows.end()) {
                    return;
                }
                const auto& window = found->second;
                const float scale = placement.screenScale > 0.0f ? placement.screenScale : 1.0f;
                const float minWidth = window.minSize.width * scale;
                const float minHeight = window.minSize.height * scale;
                ScreenRect rect{ .left = placement.screenX,
                    .top = placement.screenY,
                    .width = static_cast<float>(canvas.pixelWidth()) * scale,
                    .height = static_cast<float>(canvas.pixelHeight()) * scale };
                const bool mine = _canvas == &canvas;
                if (mine && _released) {
                    rect = _rect;
                } else if (mine) {
                    const ImVec2 cursor = cursorOnScreen();
                    rect = dragWindow(_start, _gesture, cursor.x - _startCursor.x, cursor.y - _startCursor.y, minWidth, minHeight);
                }
                const auto screen = render::screenSize();
                if (screen.width > 0 && screen.height > 0) {
                    rect = keepWindowOnScreen(rect, static_cast<float>(screen.width), static_cast<float>(screen.height), minWidth, minHeight);
                }
                canvas.setPixelSize(static_cast<int>(std::lround(rect.width / scale)), static_cast<int>(std::lround(rect.height / scale)));
                placement.screenX = rect.left;
                placement.screenY = rect.top;
                if (!mine) {
                    return;
                }
                _rect = rect;
                if (_released) {
                    const auto onChanged = window.onChanged;
                    end();
                    if (onChanged) {
                        onChanged(CanvasRect{ .left = rect.left,
                            .top = rect.top,
                            .width = static_cast<float>(canvas.pixelWidth()) * scale,
                            .height = static_cast<float>(canvas.pixelHeight()) * scale });
                    }
                }
            }

            /**
             * The grips of the window's bottom corners, faint, and in the accent while the cursor is on one that a press
             * would take or its drag lasts. A left press that no item takes, with no popup open and the mod allowing it,
             * starts a drag: a resize on a grip, else a move. Its button let go ends it.
             */
            void draw(const Canvas& canvas, const CanvasPlacement& placement, const float displayX, const float displayY)
            {
                const auto found = _windows.find(&canvas);
                if (found == _windows.end()) {
                    return;
                }
                const auto& window = found->second;
                const float width = static_cast<float>(canvas.pixelWidth());
                const float height = static_cast<float>(canvas.pixelHeight());
                const ImVec2 mouse = ImGui::GetIO().MousePos;

                WindowGesture lit = WindowGesture::None;
                if (_canvas == &canvas) {
                    lit = _gesture;
                    _released = _released || !ImGui::IsMouseDown(ImGuiMouseButton_Left);
                } else if (!_canvas && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && !ImGui::IsAnyItemHovered() && !ImGui::IsAnyItemActive() &&
                           !ImGui::IsPopupOpen(0u, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) {
                    const WindowGesture grip = gripAt(mouse.x - displayX, mouse.y - displayY, width, height, (std::max)(WINDOW_GRIP_HIT_PIXELS, gripSide(canvas)));
                    lit = grip;
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && (!window.dragsAllowed || window.dragsAllowed())) {
                        const float scale = placement.screenScale > 0.0f ? placement.screenScale : 1.0f;
                        _canvas = &canvas;
                        _gesture = grip == WindowGesture::None ? WindowGesture::Move : grip;
                        _start = { .left = placement.screenX, .top = placement.screenY, .width = width * scale, .height = height * scale };
                        _rect = _start;
                        _startCursor = cursorOnScreen();
                        _released = false;
                    }
                }
                drawGrips(canvas, displayX, displayY, lit);
            }

        private:
            WindowDrag() = default;

            /**
             * How far the grip reaches along each side from the corner: WINDOW_GRIP_PIXELS, and past the corner's curve by
             * the border at least, so it never shrinks to the sliver between the curve and its chord.
             */
            static float gripSide(const Canvas& canvas)
            {
                return (std::max)(WINDOW_GRIP_PIXELS, canvas.cornerRadius() + canvas.borderThickness());
            }

            /**
             * The grip of each bottom corner, as Dear ImGui draws a window's: it fills the corner inside the canvas's
             * border, along the curve of the border's inner edge, to gripSide along each side.
             */
            static void drawGrips(const Canvas& canvas, const float displayX, const float displayY, const WindowGesture lit)
            {
                const auto& colors = controls::get().colors();
                const float border = canvas.borderThickness();
                const float radius = canvas.cornerRadius();
                const float leg = gripSide(canvas);
                const float left = displayX;
                const float right = displayX + static_cast<float>(canvas.pixelWidth());
                const float bottom = displayY + static_cast<float>(canvas.pixelHeight());
                ImDrawList* drawList = ImGui::GetWindowDrawList();
                drawList->PushClipRect(ImVec2(left, displayY), ImVec2(right, bottom), false);

                drawList->PathLineTo(ImVec2(left + leg, bottom - border));
                if (radius > border) {
                    drawList->PathArcTo(ImVec2(left + radius, bottom - radius), radius - border, QUARTER_TURN, QUARTER_TURN * 2.0f);
                } else {
                    drawList->PathLineTo(ImVec2(left + border, bottom - border));
                }
                drawList->PathLineTo(ImVec2(left + border, bottom - leg));
                drawList->PathFillConvex(lit == WindowGesture::ResizeLeft ? colors.accent : colors.rule);

                drawList->PathLineTo(ImVec2(right - border, bottom - leg));
                if (radius > border) {
                    drawList->PathArcTo(ImVec2(right - radius, bottom - radius), radius - border, 0.0f, QUARTER_TURN);
                } else {
                    drawList->PathLineTo(ImVec2(right - border, bottom - border));
                }
                drawList->PathLineTo(ImVec2(right - leg, bottom - border));
                drawList->PathFillConvex(lit == WindowGesture::ResizeRight ? colors.accent : colors.rule);

                drawList->PopClipRect();
            }

            void end()
            {
                _canvas = nullptr;
                _gesture = WindowGesture::None;
                _released = false;
            }

            std::unordered_map<const Canvas*, CanvasWindow> _windows;

            const Canvas* _canvas = nullptr;
            WindowGesture _gesture = WindowGesture::None;
            // the rectangle the drag started on, and the cursor then, both in screen pixels
            ScreenRect _start;
            ImVec2 _startCursor;
            // the rectangle last drawn, which a drag let go keeps
            ScreenRect _rect;
            // the button is up: the next placement hands the rectangle to the mod and ends the drag
            bool _released = false;
        };
    }

    void forgetWindow(const Canvas* canvas)
    {
        WindowDrag::get().forget(canvas);
    }

    void InputSource::placeWindow(Canvas& canvas, CanvasPlacement& placement)
    {
        WindowDrag::get().place(canvas, placement);
    }

    void InputSource::drawWindow(const Canvas& canvas, const CanvasPlacement& placement, const float displayX, const float displayY)
    {
        WindowDrag::get().draw(canvas, placement, displayX, displayY);
    }
}

namespace f4cf::imgui
{
    /**
     * Makes the interactive canvas a window: a left press on it that no item takes moves it, and a press on the grip of a
     * bottom corner resizes it, while the button is held. The canvas is drawn wholly on the screen and at least its least
     * size, also when its placement gives more or less, and its pixel size follows a resize at its placement's scale. The
     * mod's placement gives where it is, and keeps the rectangle onChanged hands it. Called again, it replaces the window.
     */
    void setWindow(const Canvas& canvas, CanvasWindow window)
    {
        internal::WindowDrag::get().set(canvas, std::move(window));
    }
}
