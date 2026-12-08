#include "PanelCornerResize.h"

#include <algorithm>
#include <unordered_map>

#include <imgui.h>

#include "ImGuiKeyboard.h"
#include "PanelResizeLogic.h"
#include "core/common/CommonUtils.h"
#include "core/imgui/CanvasGrip.h"
#include "core/imgui/InputSource.h"
#include "core/imgui/controls/Controls.h"

namespace f4cf::imgui::internal
{
    namespace
    {
        PanelSize panelSize(const CanvasSize& size)
        {
            return { .width = size.width, .height = size.height };
        }

        /**
         * The canvases a corner drag resizes, and the drag of one: one at a time, as the trigger of the hand that owns the
         * pointer holds one. A drag starts in the canvas's ImGui window, after its content, where ImGui knows whether an
         * item took the pull, and resizes the canvas from then until the trigger is let go. Game thread.
         */
        class CornerDrag
        {
        public:
            static CornerDrag& get()
            {
                static CornerDrag instance;
                return instance;
            }

            void set(const Canvas& canvas, CornerResize resize)
            {
                _resizes[&canvas] = std::move(resize);
            }

            void forget(const Canvas* canvas)
            {
                _resizes.erase(canvas);
                if (_canvas == canvas) {
                    _canvas = nullptr;
                }
            }

            /**
             * The grip of the bottom right corner, faint, and in the accent while the pointer is on it or its drag lasts.
             * A pull of the trigger on it that no item takes, with no popup and no keyboard open and the canvas allowing
             * it, starts a drag, with the press's pulse. Each frame of the drag the size follows the pointer from where it
             * started, and the trigger let go hands the size to the canvas's owner.
             */
            void draw(const Canvas& canvas, const float displayX, const float displayY)
            {
                const auto found = _resizes.find(&canvas);
                if (found == _resizes.end()) {
                    return;
                }
                const CornerResize& resize = found->second;
                const float width = static_cast<float>(canvas.pixelWidth());
                const float height = static_cast<float>(canvas.pixelHeight());
                const GripFrame frame{ .origin = ImVec2(displayX, displayY), .size = ImVec2(width, height), .border = canvas.borderThickness(), .radius = canvas.cornerRadius() };
                const ImVec2 mouse = ImGui::GetIO().MousePos;

                bool lit = false;
                if (_canvas == &canvas) {
                    lit = true;
                    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                        _canvas = nullptr;
                        if (resize.resized) {
                            resize.resized(_size);
                        }
                    } else {
                        const PanelSize size =
                            dragCorner(panelSize(_start), mouse.x - _startMouse.x, mouse.y - _startMouse.y, panelSize(resize.minSize), panelSize(resize.maxSize));
                        if (!common::fEqual(size.width, _size.width) || !common::fEqual(size.height, _size.height)) {
                            const CanvasSize from = _size;
                            _size = { .width = size.width, .height = size.height };
                            if (resize.resizing) {
                                resize.resizing(from, _size);
                            }
                        }
                    }
                } else if (!_canvas && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && !ImGui::IsAnyItemHovered() && !ImGui::IsAnyItemActive() &&
                           !ImGui::IsPopupOpen(0u, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) && !keyboard().isOpen()) {
                    const float hit = (std::max)(PANEL_GRIP_HIT_PIXELS, gripSide(frame, PANEL_GRIP_PIXELS));
                    lit = gripAt(mouse.x - displayX, mouse.y - displayY, width, height, hit) == WindowGesture::ResizeRight;
                    if (lit && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && (!resize.allowed || resize.allowed())) {
                        _canvas = &canvas;
                        _start = { .width = width, .height = height };
                        _size = _start;
                        _startMouse = mouse;
                        controls::get().pulse();
                    }
                }
                drawGrips(frame, false, PANEL_GRIP_PIXELS, PANEL_GRIP_HIT_PIXELS, lit ? WindowGesture::ResizeRight : WindowGesture::None);
            }

        private:
            CornerDrag() = default;

            std::unordered_map<const Canvas*, CornerResize> _resizes;

            const Canvas* _canvas = nullptr;
            // the size the drag started at and the pointer then, and the size it gave last, in the canvas's pixels
            CanvasSize _start;
            ImVec2 _startMouse;
            CanvasSize _size;
        };
    }

    /**
     * Lets the trigger resize the interactive canvas by the grip of its bottom right corner, within the sizes given, and
     * tells the canvas's owner, which sizes the canvas: the drag does not. Called again, it replaces the resize.
     */
    void setCornerResize(const Canvas& canvas, CornerResize resize)
    {
        CornerDrag::get().set(canvas, std::move(resize));
    }

    void forgetCornerResize(const Canvas* canvas)
    {
        CornerDrag::get().forget(canvas);
    }

    /**
     * Nothing on VR: a canvas's placement is its owner's, and a corner drag sizes it through its owner.
     */
    void InputSource::placeWindow(Canvas&, CanvasPlacement&)
    {}

    void InputSource::drawWindow(const Canvas& canvas, const CanvasPlacement&, const float displayX, const float displayY)
    {
        CornerDrag::get().draw(canvas, displayX, displayY);
    }
}
