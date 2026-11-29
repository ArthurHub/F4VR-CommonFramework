#include "ImGuiCanvas.h"

#include <algorithm>

#include "ImGuiDevBench.h"
#include "ImGuiLayer.h"
#include "core/ModBase.h"

namespace f4cf::imgui
{
    Canvas::Canvas(std::string name, const int pixelWidth, const int pixelHeight)
        : _name(std::move(name)),
          _pixelWidth(std::clamp(pixelWidth, 1, MAX_CANVAS_PIXEL_SIZE)),
          _pixelHeight(std::clamp(pixelHeight, 1, MAX_CANVAS_PIXEL_SIZE))
    {
        // Registering the pump here, on the first canvas ever built, is what keeps ImGui out of mods
        // that never draw one: ModBase names no symbol in this subsystem, so with static-library
        // semantics none of its object files - and therefore none of ImGui - is pulled into such a
        // mod at all. Once a canvas exists the framework pumps it, with nothing for the mod to
        // remember to call. The layer's devbench actions come with it.
        static const bool pumpRegistered = [] {
            registerFrameEndCallback([] {
                internal::Layer::get().onFrameEnd();
            });
            internal::addDevbenchActions();
            return true;
        }();
        static_cast<void>(pumpRegistered);

        internal::Layer::get().registerCanvas(this);
    }

    Canvas::~Canvas()
    {
        internal::Layer::get().unregisterCanvas(this);
    }

    void Canvas::setContent(ContentCallback content)
    {
        _content = std::move(content);
    }

    void Canvas::setPlacement(PlacementProvider placement)
    {
        _placement = std::move(placement);
    }

    void Canvas::setPixelSize(const int pixelWidth, const int pixelHeight)
    {
        _pixelWidth = std::clamp(pixelWidth, 1, maxPixelSize());
        _pixelHeight = std::clamp(pixelHeight, 1, maxPixelSize());
    }

    /**
     * Whether the canvas has a texture of its own, of the canvas's size, in place of a part of the atlas the
     * canvases share. Off by default. It is for the one large canvas that is a mod's whole UI:
     * - It can be as large as MAX_DEDICATED_CANVAS_PIXEL_SIZE a side, where the atlas holds
     *   MAX_CANVAS_PIXEL_SIZE.
     * - While it is shown it is ImGui's display. ImGui keeps what the content opens inside its display, so
     *   a combo's list, a popup and a dialog stay inside the canvas, and a dialog is centered on it. In the
     *   atlas they are placed against the atlas, and the part beside the canvas's own rectangle is not shown.
     * - ImGui has one display, so while it is shown it is the only canvas the mod draws: the others are not
     *   drawn, and their content does not run, until it is hidden. Of two dedicated canvases that are shown,
     *   the one created first is drawn.
     * The texture is created when the canvas is first drawn, and again when its size changes.
     */
    void Canvas::setDedicated(const bool dedicated)
    {
        _dedicated = dedicated;

        // back inside what it may have now
        setPixelSize(_pixelWidth, _pixelHeight);
        setAvailableContentSize(_availableContentSize);
    }

    /**
     * Whether the canvas is drawn in an ImGui context of its own, the framework's, in place of the one the mod's
     * canvases share. It is for a canvas of the framework's, shown beside the mod's dedicated canvas:
     * - It is drawn beside a dedicated canvas, which is otherwise the only canvas shown, and only while one of
     *   the mod's canvases is drawn too, as the contexts share the font atlas the main one updates.
     * - Its own context is its display, with a texture of the canvas's size, as for a dedicated canvas.
     * - Nothing it does reaches the main context, so a text field there stays edited.
     * - Interactive, a ray on it is not ImGui's mouse: each hand on it is told apart (Pointer::ownCanvasHand), for
     *   the keyboard to press its keys with. Of two such canvases that are shown, the one created first is drawn.
     */
    void Canvas::setOwnContext(const bool ownContext)
    {
        _ownContext = ownContext;

        // back inside what it may have now
        setPixelSize(_pixelWidth, _pixelHeight);
        setAvailableContentSize(_availableContentSize);
    }

    void Canvas::setOccluded(const bool occluded)
    {
        _occluded = occluded;
    }

    /**
     * Whether the canvas takes the pointer. Off by default: the canvas then only shows its content.
     * With it on, the ray of a wand moves ImGui's mouse over the canvas and the wand's trigger is the mouse
     * button, so its widgets are hovered, pressed and dragged as ImGui does it. A wand whose ray is on the
     * canvas is hidden from the game. imgui::pointer() says what the pointer does, and sets which hand
     * points and from where.
     */
    void Canvas::setInteractive(const bool interactive)
    {
        _interactive = interactive;
    }

    void Canvas::setTextColor(const render::Color& color)
    {
        _textColor = color;
    }

    void Canvas::setBackgroundColor(const render::Color& color)
    {
        _background = color;
    }

    void Canvas::setBorder(const render::Color& color, const float thicknessPixels, const float cornerRadiusPixels)
    {
        _borderColor = color;
        _borderThickness = (std::max)(0.0f, thicknessPixels);
        _cornerRadius = (std::max)(0.0f, cornerRadiusPixels);
    }

    void Canvas::clearBorder()
    {
        // the rounding is deliberately kept: it shapes the background, which is still there
        _borderThickness = 0.0f;
    }

    void Canvas::setCornerRadius(const float pixels)
    {
        _cornerRadius = (std::max)(0.0f, pixels);
    }

    void Canvas::setPadding(const CanvasPadding& padding)
    {
        // a negative side would push the content out over the border instead of away from it
        _padding = { (std::max)(0.0f, padding.top), (std::max)(0.0f, padding.right), (std::max)(0.0f, padding.bottom), (std::max)(0.0f, padding.left) };
    }

    void Canvas::setPadding(const float pixels)
    {
        const float side = (std::max)(0.0f, pixels);
        setPadding(CanvasPadding{ side, side, side, side });
    }

    void Canvas::setAvailableContentSize(const CanvasSize& size)
    {
        const float limit = static_cast<float>(maxPixelSize());
        _availableContentSize = { .width = std::clamp(size.width, 0.0f, limit), .height = std::clamp(size.height, 0.0f, limit) };
    }

    void Canvas::setMeasuredContentSize(const CanvasSize& size)
    {
        _measuredContentSize = size;
    }

    void Canvas::setVisible(const bool visible)
    {
        _visible = visible;
    }

    bool Canvas::isVisible() const
    {
        return _visible;
    }

    const std::string& Canvas::name() const
    {
        return _name;
    }

    int Canvas::pixelWidth() const
    {
        return _pixelWidth;
    }

    int Canvas::pixelHeight() const
    {
        return _pixelHeight;
    }

    const ContentCallback& Canvas::content() const
    {
        return _content;
    }

    const PlacementProvider& Canvas::placement() const
    {
        return _placement;
    }
}
