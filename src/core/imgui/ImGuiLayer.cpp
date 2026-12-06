#include "ImGuiLayer.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include <imgui_impl_dx11.h>
#include <imgui_internal.h>

#include "ImGuiFonts.h"
#include "ImGuiImage.h"
#include "ImGuiRenderer.h"
#include "ImGuiRuntime.h"
#include "ImGuiSettings.h"
#include "ImGuiTextures.h"
#include "InputSource.h"
#include "core/common/MatrixUtils.h"
#include "core/imgui/controls/Controls.h"
#include "core/imgui/controls/Targets.h"
#include "core/perf/Perf.h"
#include "core/render/RenderUtils.h"

// the font texture's requests and the rasterizing at the framebuffer scale are ImGui 1.92's
#if IMGUI_VERSION_NUM < 19290
#error "The FO4 Common Framework needs Dear ImGui 1.92.9: add { \"name\": \"imgui\", \"version\": \"1.92.9\" } to the overrides of the mod's vcpkg.json"
#endif

namespace f4cf::imgui::internal
{
    namespace
    {
        // The shared canvas atlas in ImGui's 1x layout pixels, square. Every canvas is an ImGui window
        // packed into a sub-rect of it, so N canvases still cost one ImGui frame, one rasterization
        // pass and one draw; the texture behind it is larger by the supersample factor on each side.
        constexpr int ATLAS_WIDTH = MAX_CANVAS_PIXEL_SIZE;
        constexpr int ATLAS_HEIGHT = MAX_CANVAS_PIXEL_SIZE;

        // ImGui asserts on a non-positive delta; also stops a load-hitch from animating wildly.
        constexpr float MIN_DELTA_SECONDS = 1.0f / 1000.0f;
        constexpr float MAX_DELTA_SECONDS = 1.0f / 10.0f;

        /**
         * Shelf packer: fill a row left to right, drop to a new row when the next canvas does not
         * fit. v1 has a single canvas, so this is "the whole atlas"; it is here because retrofitting
         * packing later would mean rewriting the render path (world-anchored elements, of which
         * there can be dozens, are the same machinery with many small sub-rects).
         */
        struct ShelfPacker
        {
            int cursorX = 0;
            int cursorY = 0;
            int shelfHeight = 0;

            bool place(const int width, const int height, int& outX, int& outY)
            {
                if (width > ATLAS_WIDTH || height > ATLAS_HEIGHT) {
                    return false;
                }
                if (cursorX + width > ATLAS_WIDTH) {
                    cursorX = 0;
                    cursorY += shelfHeight;
                    shelfHeight = 0;
                }
                if (cursorY + height > ATLAS_HEIGHT) {
                    return false;
                }
                outX = cursorX;
                outY = cursorY;
                cursorX += width;
                shelfHeight = (std::max)(shelfHeight, height);
                return true;
            }
        };

        bool resolvePlacement(const Canvas* canvas, CanvasPlacement& placement)
        {
            return !canvas->placement() || canvas->placement()(placement);
        }

        // no scrollbar: the content child can be given more room than the window, and a scrollbar is what
        // ImGui would otherwise answer that with
        constexpr ImGuiWindowFlags CANVAS_FLAGS = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                                  ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav |
                                                  ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar;
    }

    /**
     * The layer, made on first use: a mod may declare a Canvas at namespace scope, whose constructor registers it
     * before this translation unit's statics would be made.
     */
    Layer& Layer::get()
    {
        static Layer instance;
        return instance;
    }

    /**
     * The atlas texture's side and the scale from layout to texture pixels, from the runtime's factor as a frame of the
     * canvases begins. A changed factor makes the textures again at their new size, as the renderer makes a texture of a
     * new size, and both contexts rasterize at the new scale, so ImGui bakes the glyphs again.
     */
    void Layer::updateAtlasScale()
    {
        const int size = static_cast<int>(std::ceil(static_cast<float>(ATLAS_WIDTH) * atlasFactor()));
        if (size == _atlasTextureSize) {
            return;
        }
        _atlasTextureSize = size;
        _atlasScale = static_cast<float>(_atlasTextureSize) / static_cast<float>(ATLAS_WIDTH);
        if (!_contextReady) {
            return;
        }
        ImGui::GetIO().DisplayFramebufferScale = ImVec2(_atlasScale, _atlasScale);
        if (_ownContext) {
            ImGuiContext* main = ImGui::GetCurrentContext();
            ImGui::SetCurrentContext(_ownContext);
            ImGui::GetIO().DisplayFramebufferScale = ImVec2(_atlasScale, _atlasScale);
            ImGui::SetCurrentContext(main);
        }
        logger::info("ImGui canvases rasterized at {:.2f}x", _atlasScale);
    }

    Layer::FrameDisplay Layer::atlasDisplay() const
    {
        return { .width = ATLAS_WIDTH, .height = ATLAS_HEIGHT, .textureWidth = _atlasTextureSize, .textureHeight = _atlasTextureSize };
    }

    /**
         * The display that is the given canvas, dedicated or the own context's, with a texture of its own. Its
         * texture is a whole number of pixels, so the canvas can end a part of a pixel before the texture's edge.
         */
    Layer::FrameDisplay Layer::canvasDisplay(const Canvas& canvas, const PassTarget target) const
    {
        return { .width = canvas.pixelWidth(),
            .height = canvas.pixelHeight(),
            .textureWidth = static_cast<int>(std::ceil(static_cast<float>(canvas.pixelWidth()) * _atlasScale)),
            .textureHeight = static_cast<int>(std::ceil(static_cast<float>(canvas.pixelHeight()) * _atlasScale)),
            .target = target };
    }

    /**
         * Create the ImGui context and its DX11 backend once. The context is created on the game
         * thread and never swapped, so the render thread's reads of it are stable.
         */
    bool Layer::ensureContext()
    {
        if (_contextReady) {
            return true;
        }

        auto* device = render::getDevice();
        auto* context = render::getContext();
        if (!device || !context) {
            return false;
        }

        IMGUI_CHECKVERSION();
        if (!ImGui::CreateContext()) {
            return false;
        }

        auto& io = ImGui::GetIO();
        // no imgui.ini next to the game exe, and no OS cursor: canvases are pointed at, not moused
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.MouseDrawCursor = false;
        // Every event is taken in the frame it is given in. ImGui's own way takes a moved mouse and a
        // turned wheel in separate frames, and the pointer gives both in every frame while it scrolls,
        // so they would pile up and the pointer would fall behind the hand.
        io.ConfigInputTrickleEventQueue = false;
        io.DisplaySize = ImVec2(static_cast<float>(ATLAS_WIDTH), static_cast<float>(ATLAS_HEIGHT));
        // laid out at 1x and rasterized at the atlas scale: ImGui bakes the glyphs of every size at it,
        // and its DX11 backend sets its viewport and clip rects from it
        io.DisplayFramebufferScale = ImVec2(_atlasScale, _atlasScale);

        // the theme's style is set over ImGui's dark one as the first frame begins
        ImGui::StyleColorsDark();
        loadCanvasFont(controls::get().theme().bodyFontSize);

        if (!ImGui_ImplDX11_Init(device, context)) {
            ImGui::DestroyContext();
            return false;
        }
        InputSource::get().install();

        _lastFrameTime = std::chrono::steady_clock::now();
        _contextReady = true;
        logger::info("ImGui context ready ({:.2f}x supersampled)", _atlasScale);
        return true;
    }

    /**
         * Create the own context once, after the main one, and leave the main one current. It shares the main
         * context's font atlas, which the main context owns and updates as its frame begins, so it is drawn only
         * in a frame the main context drew first.
         * It shares the main context's DX11 backend data too, which is the device's and no context's: the render
         * thread draws either context's frame with whichever one is current, as the game thread switches them.
         */
    bool Layer::ensureOwnContext()
    {
        if (_ownContext) {
            return true;
        }

        ImGuiContext* main = ImGui::GetCurrentContext();
        const ImGuiIO& mainIo = ImGui::GetIO();
        ImGuiContext* own = ImGui::CreateContext(mainIo.Fonts);
        if (!own) {
            return false;
        }

        ImGui::SetCurrentContext(own);
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.MouseDrawCursor = false;
        io.DisplayFramebufferScale = mainIo.DisplayFramebufferScale;
        // ImGui checks that the contexts that share an atlas agree on who makes its textures
        io.BackendFlags = mainIo.BackendFlags;
        io.BackendRendererName = mainIo.BackendRendererName;
        io.BackendRendererUserData = mainIo.BackendRendererUserData;
        ImGui::StyleColorsDark();
        ImGui::SetCurrentContext(main);

        _ownContext = own;
        logger::info("ImGui own context ready, sharing the font atlas");
        return true;
    }

    float Layer::frameDeltaSeconds()
    {
        const auto now = std::chrono::steady_clock::now();
        const auto delta = std::chrono::duration<float>(now - _lastFrameTime).count();
        _lastFrameTime = now;
        return std::clamp(delta, MIN_DELTA_SECONDS, MAX_DELTA_SECONDS);
    }

    /**
         * The canvas's quad: its corners from its placement, as the runtime places it (placeQuad), and its part of the
         * display's texture, the canvas's rectangle in the display, at the atlas scale.
         */
    CanvasQuad Layer::buildQuad(const CanvasPlacement& placement, const FrameDisplay& display, const int x, const int y, const int width, const int height,
        const RE::NiPoint3& viewer, const bool occluded) const
    {
        CanvasQuad quad;
        placeQuad(quad, placement, width, height, viewer);
        const float toU = _atlasScale / static_cast<float>(display.textureWidth);
        const float toV = _atlasScale / static_cast<float>(display.textureHeight);
        quad.u0 = static_cast<float>(x) * toU;
        quad.v0 = static_cast<float>(y) * toV;
        quad.u1 = static_cast<float>(x + width) * toU;
        quad.v1 = static_cast<float>(y + height) * toV;
        quad.occluded = occluded;
        return quad;
    }

    ClonedDrawData::~ClonedDrawData()
    {
        for (ImDrawList* list : drawData.CmdLists) {
            IM_DELETE(list);
        }
        drawData.CmdLists.clear();
    }

    void ClonedDrawData::copyFrom(const ImDrawData& source)
    {
        for (ImDrawList* list : drawData.CmdLists) {
            IM_DELETE(list);
        }
        drawData.CmdLists.clear();

        drawData.Valid = source.Valid;
        drawData.TotalIdxCount = source.TotalIdxCount;
        drawData.TotalVtxCount = source.TotalVtxCount;
        drawData.DisplayPos = source.DisplayPos;
        drawData.DisplaySize = source.DisplaySize;
        drawData.FramebufferScale = source.FramebufferScale;
        drawData.OwnerViewport = nullptr; // the viewport is game-thread state; the renderer does not use it
        for (const ImDrawList* list : source.CmdLists) {
            ImDrawList* clone = list->CloneOutput();
            // A command names a texture of ImGui's by the texture, whose id is read here: ImGui may destroy
            // the texture before the render thread draws the clone. The textures list stays empty, as the
            // game thread has answered its requests (Textures::update).
            for (ImDrawCmd& command : clone->CmdBuffer) {
                command.TexRef = ImTextureRef(command.TexRef.GetTexID());
            }
            drawData.CmdLists.push_back(clone);
        }
    }

    void Layer::registerCanvas(Canvas* canvas)
    {
        if (std::ranges::find(_canvases, canvas) == _canvases.end()) {
            _canvases.push_back(canvas);
        }
    }

    void Layer::unregisterCanvas(Canvas* canvas)
    {
        std::erase(_canvases, canvas);
        InputSource::get().onCanvasRemoved(canvas);
    }

    Layer::PackedCanvas Layer::packCanvas(Canvas* canvas, const CanvasPlacement& placement, const FrameDisplay& display, const int x, const int y, const RE::NiPoint3& viewer) const
    {
        return PackedCanvas{ .canvas = canvas,
            .x = x,
            .y = y,
            .placement = placement,
            .quad = buildQuad(placement, display, x, y, canvas->pixelWidth(), canvas->pixelHeight(), viewer, canvas->isOccluded()) };
    }

    /**
         * The canvas's window in the current ImGui frame: its background and border, and its content in a child
         * of the padded rectangle, which is measured.
         */
    void Layer::drawCanvasWindow(const PackedCanvas& entry)
    {
        const auto& textColor = entry.canvas->textColor();
        const auto& background = entry.canvas->backgroundColor();
        const auto& borderColor = entry.canvas->borderColor();
        const float borderThickness = entry.canvas->borderThickness();

        // A border is stroked centred on its rectangle's edge. The window is inset by half the
        // thickness so the whole stroke lands inside the canvas's atlas slot: the border grows
        // inward from the canvas's edge, as a vrui::UIPanel's does, and never reaches the
        // neighbouring slot.
        const float halfBorder = borderThickness * 0.5f;
        const float windowX = static_cast<float>(entry.x) + halfBorder;
        const float windowY = static_cast<float>(entry.y) + halfBorder;
        const float windowWidth = (std::max)(1.0f, static_cast<float>(entry.canvas->pixelWidth()) - borderThickness);
        const float windowHeight = (std::max)(1.0f, static_cast<float>(entry.canvas->pixelHeight()) - borderThickness);
        ImGui::SetNextWindowPos(ImVec2(windowX, windowY));
        ImGui::SetNextWindowSize(ImVec2(windowWidth, windowHeight));

        // Pushed per canvas so canvases in one frame can differ, and popped whether or not Begin
        // returned true: an unbalanced stack corrupts every canvas after this one.
        //
        // ImGui's WindowPadding is one number per axis, so per-side padding cannot come from it.
        // The window gets none and the content goes in a child sized to the padded rectangle,
        // which also gives stretch-to-fit items (a separator, a full-width progress bar) the
        // right edge to stretch to.
        //
        // Begin takes the padding and the border for the canvas window, so both are popped right
        // after it: a popup, a dialog or a bordered child the content opens has ImGui's own.
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(textColor.r, textColor.g, textColor.b, textColor.a));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        const bool windowOpen = ImGui::Begin(entry.canvas->name().c_str(), nullptr, CANVAS_FLAGS);
        ImGui::PopStyleVar(2);
        if (windowOpen) {
            // The canvas draws the window's background and border itself. One radius rounds both, so
            // no background shows past the border at a corner; taking off the inset puts the border's
            // outer arc on the radius asked for. Clipped to the slot rather than the window, since half
            // the stroke lies outside the window rect.
            ImDrawList* drawList = ImGui::GetWindowDrawList();
            const ImVec2 windowMin(windowX, windowY);
            const ImVec2 windowMax(windowX + windowWidth, windowY + windowHeight);
            const float rounding = (std::max)(0.0f, entry.canvas->cornerRadius() - halfBorder);
            drawList->PushClipRect(ImVec2(static_cast<float>(entry.x), static_cast<float>(entry.y)),
                ImVec2(static_cast<float>(entry.x + entry.canvas->pixelWidth()), static_cast<float>(entry.y + entry.canvas->pixelHeight())),
                false);
            drawList->AddRectFilled(windowMin, windowMax, ImGui::ColorConvertFloat4ToU32(ImVec4(background.r, background.g, background.b, background.a)), rounding);
            if (borderThickness > 0.0f) {
                drawList->AddRect(windowMin,
                    windowMax,
                    ImGui::ColorConvertFloat4ToU32(ImVec4(borderColor.r, borderColor.g, borderColor.b, borderColor.a)),
                    rounding,
                    borderThickness);
            }
            drawList->PopClipRect();

            // the window starts half a border in, so each side adds its padding plus the border's
            // other half to clear the inner edge
            const auto& padding = entry.canvas->padding();
            const float contentX = windowX + padding.left + halfBorder;
            const float contentY = windowY + padding.top + halfBorder;
            const float contentWidth = (std::max)(1.0f, windowWidth - padding.left - padding.right - borderThickness);
            const float contentHeight = (std::max)(1.0f, windowHeight - padding.top - padding.bottom - borderThickness);

            // A canvas sized to its content lays it out in more room than it shows, so the content is
            // measured against that room rather than against last frame's size - in which wrapped text
            // would stay wrapped and a stretched item keep the width it had, so the canvas could never
            // grow past the one or shrink past the other. The clip is the shown rectangle, and a child
            // takes its clip from its parent's, so what runs past it stops at the padding instead of
            // drawing over it. No scrollbar in that room either: one would take width from the content
            // and change what was measured.
            const CanvasSize& available = entry.canvas->availableContentSize();
            const float roomWidth = available.width > 0.0f ? available.width : contentWidth;
            const float roomHeight = available.height > 0.0f ? available.height : contentHeight;
            const bool roomGiven = available.width > 0.0f || available.height > 0.0f;
            ImGui::PushClipRect(ImVec2(contentX, contentY), ImVec2(contentX + contentWidth, contentY + contentHeight), true);
            ImGui::SetCursorPos(ImVec2(padding.left + halfBorder, padding.top + halfBorder));
            if (ImGui::BeginChild("content", ImVec2(roomWidth, roomHeight), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground | (roomGiven ? ImGuiWindowFlags_NoScrollbar : 0))) {
                // the group's rectangle is everything the content laid out, which is what measures it;
                // rounded up so the size it is given back never clips its last column of pixels
                ImGui::BeginGroup();
                {
                    F4CF_PERF_SCOPE("content");
                    // a target is kept in the canvas's pixels, the pointer's space, from the canvas's top left
                    controls::targets().beginCanvas(ImVec2(static_cast<float>(entry.x), static_cast<float>(entry.y)));
                    entry.canvas->content()();
                }
                ImGui::EndGroup();
                const ImVec2 measured = ImGui::GetItemRectSize();
                entry.canvas->setMeasuredContentSize(CanvasSize{ .width = std::ceil(measured.x), .height = std::ceil(measured.y) });
            }
            ImGui::EndChild(); // unconditional: ImGui asserts on an unmatched BeginChild
            ImGui::PopClipRect();

            // a window's grips, and the press that starts its drag, once the content has taken its own presses
            InputSource::get().drawWindow(*entry.canvas, entry.placement, static_cast<float>(entry.x), static_cast<float>(entry.y));
        }
        ImGui::End();
        ImGui::PopStyleColor();
    }

    /**
         * One ImGui frame of the current context, with the given canvases in it, rasterized into the display's
         * texture. Its texture writes are added to the given ones. The main context's frame also tells the input source
         * whether ImGui uses the mouse, which it does as the frame begins.
         */
    FramePass Layer::buildPass(const std::vector<PackedCanvas>& packed, const FrameDisplay& display, const float deltaSeconds, const bool mainContext, const RE::NiPoint3& viewer,
        std::vector<TextureWrite>& textureWrites) const
    {
        // ImGui keeps what the content opens inside its display: a combo's list, a popup, a dialog
        auto& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(static_cast<float>(display.width), static_cast<float>(display.height));
        io.DeltaTime = deltaSeconds;

        {
            F4CF_PERF_SCOPE("build");
            if (mainContext) {
                // the theme's style before the frame begins, as ImGui reads its font size then
                controls::get().updateImGuiStyle();
                // the CJK fonts the faces take in once loaded, while neither context is in a frame
                updateCanvasCjkFonts();
                ImGui_ImplDX11_NewFrame();
            }
            ImGui::NewFrame();
            if (mainContext) {
                InputSource::get().setWanted(io.WantCaptureMouse);
                // the controls' state of the frame, as every canvas's content is drawn in it
                controls::get().beginFrame(deltaSeconds);
            }

            // ImGui's anti-aliasing fringe is one layout pixel; scaled by this it stays one atlas pixel instead of
            // softening every edge by the atlas scale. NewFrame sets it to 1, and each window takes it as it begins,
            // so set here it reaches every window of the frame, the popups the content opens too.
            ImGui::GetDrawListSharedData()->InitialFringeScale = 1.0f / _atlasScale;

            for (const auto& entry : packed) {
                drawCanvasWindow(entry);
            }
            if (mainContext) {
                controls::get().endFrame();
            }
            ImGui::Render();
        }

        {
            // the same textures in each context, as they share the atlas: a part written in the frame of one is
            // written once, and a texture the frame of the other has made since is answered here
            F4CF_PERF_SCOPE("textures");
            auto writes = Textures::get().update(render::getDevice());
            textureWrites.insert(textureWrites.end(), std::make_move_iterator(writes.begin()), std::make_move_iterator(writes.end()));
        }

        FramePass pass;
        {
            F4CF_PERF_SCOPE("drawData");
            pass.drawData = std::make_shared<ClonedDrawData>();
            pass.drawData->copyFrom(*ImGui::GetDrawData());
            pass.drawData->textures = takeFrameTextures();
            Textures::get().addViews(pass.drawData->textures);
        }
        pass.target = display.target;
        pass.textureWidth = display.textureWidth;
        pass.textureHeight = display.textureHeight;
        {
            F4CF_PERF_SCOPE("quads");
            pass.quads.reserve(packed.size());
            for (const auto& entry : packed) {
                if (!entry.placement.show) {
                    continue; // laid out to be measured, not to be seen
                }
                appendDrawnQuads(pass.quads, entry.quad, entry.placement, viewer);
            }

            // Occluded quads first, so each group is one contiguous run the renderer can draw with one
            // pipeline state - and so a canvas that opted out of being hidden is not then hidden by a
            // canvas that did not. Within a group: no depth write, so quads do not occlude each other,
            // and far ones have to be drawn first.
            std::ranges::stable_sort(pass.quads, [](const CanvasQuad& lhs, const CanvasQuad& rhs) {
                if (lhs.occluded != rhs.occluded) {
                    return lhs.occluded;
                }
                return lhs.viewerDistance > rhs.viewerDistance;
            });
        }
        return pass;
    }

    /**
     * The per-frame pump, run after the mod's onFrameUpdate: build one ImGui frame containing every
     * visible canvas, or the dedicated canvas alone while one is shown, and a frame of the own context's
     * canvas beside it, clone them, and publish them with the quads to the render thread. A no-op while
     * no canvas is visible.
     */
    void Layer::onFrameEnd()
    {
        F4CF_PERF_SCOPE("imguiCanvases");
        // The idle path, while no canvas is visible: the input source lets go, and the renderer keeps the empty frame it
        // has, so no frame is built or handed over.
        std::vector<Canvas*> active;
        for (Canvas* canvas : _canvases) {
            if (canvas->isVisible() && canvas->content()) {
                active.push_back(canvas);
            }
        }
        if (active.empty()) {
            // no ImGui frame is built: the input source is on no canvas
            InputSource::get().update({}, 0.0f);
            controls::get().setThumbstickSide(0.0f);
            Renderer::get().publish({});
            return;
        }

        updateAtlasScale();
        if (!Renderer::get().ensureInstalled() || !ensureContext()) {
            if (!_contextReady && !_loggedContextFailed) {
                _loggedContextFailed = true;
                logger::warn("ImGui context not ready yet; canvases will retry on frame update");
            }
            return;
        }

        // Placements are resolved HERE, on the game thread: node->world must never be read from the
        // render thread, which is why the quads travel as finished world coordinates.
        const RE::NiPoint3 viewer = viewerPosition();

        // A dedicated canvas that is shown is ImGui's display, and ImGui has one display: the frame then
        // holds that canvas alone, and the other canvases are not drawn until it is hidden. Of two that
        // are shown it is the one created first.
        // The canvas of the own context is in a frame of its own, beside them, so it is not one of them.
        std::vector<PackedCanvas> packed;
        FrameDisplay display = atlasDisplay();
        std::vector<PackedCanvas> ownPacked;
        FrameDisplay ownDisplay;
        {
            F4CF_PERF_SCOPE("place");
            for (Canvas* canvas : active) {
                CanvasPlacement placement;
                if (canvas->isDedicated() && !canvas->hasOwnContext() && resolvePlacement(canvas, placement)) {
                    InputSource::get().placeWindow(*canvas, placement);
                    display = canvasDisplay(*canvas, PassTarget::Dedicated);
                    packed.push_back(packCanvas(canvas, placement, display, 0, 0, viewer));
                    break;
                }
            }

            // with none, the display is the atlas and every canvas is packed into it
            if (display.target == PassTarget::Atlas) {
                ShelfPacker packer;
                for (Canvas* canvas : active) {
                    CanvasPlacement placement;
                    if (canvas->isDedicated() || canvas->hasOwnContext() || !resolvePlacement(canvas, placement)) {
                        continue;
                    }
                    InputSource::get().placeWindow(*canvas, placement);
                    int x = 0;
                    int y = 0;
                    if (!packer.place(canvas->pixelWidth(), canvas->pixelHeight(), x, y)) {
                        logger::sampleWarn(5000, "Canvas '{}' does not fit the {}x{} atlas; skipped", canvas->name(), ATLAS_WIDTH, ATLAS_HEIGHT);
                        continue;
                    }
                    packed.push_back(packCanvas(canvas, placement, display, x, y, viewer));
                }
            }

            // the own context has one display too: of two of its canvases that are shown, the one created first
            for (Canvas* canvas : active) {
                CanvasPlacement placement;
                if (canvas->hasOwnContext() && resolvePlacement(canvas, placement)) {
                    ownDisplay = canvasDisplay(*canvas, PassTarget::OwnContext);
                    ownPacked.push_back(packCanvas(canvas, placement, ownDisplay, 0, 0, viewer));
                    break;
                }
            }
        }
        // the own context's canvas is drawn beside the mod's canvases, and not alone: see ensureOwnContext
        if (packed.empty()) {
            InputSource::get().update({}, 0.0f);
            controls::get().setThumbstickSide(0.0f);
            Renderer::get().publish({});
            return;
        }

        // The input source can be on the interactive canvases that are shown. With none the vector stays empty, which
        // allocates nothing. The own context's canvas is a target too, whose hands are the VR keyboard's and not ImGui's
        // mouse.
        std::vector<PointerTarget> inputTargets;
        for (const auto& entry : packed) {
            if (entry.canvas->isInteractive() && entry.placement.show) {
                inputTargets.push_back(PointerTarget{ .canvas = entry.canvas,
                    .topLeft = entry.quad.topLeft,
                    .topRight = entry.quad.topRight,
                    .bottomLeft = entry.quad.bottomLeft,
                    .curveRadius = curveRadiusOf(entry.placement),
                    .displayX = static_cast<float>(entry.x),
                    .displayY = static_cast<float>(entry.y) });
            }
        }
        for (const auto& entry : ownPacked) {
            if (entry.canvas->isInteractive() && entry.placement.show) {
                inputTargets.push_back(PointerTarget{ .canvas = entry.canvas,
                    .topLeft = entry.quad.topLeft,
                    .topRight = entry.quad.topRight,
                    .bottomLeft = entry.quad.bottomLeft,
                    .curveRadius = curveRadiusOf(entry.placement),
                    .ownContext = true });
            }
        }

        // before the frame begins, so its widgets see where the pointer or the cursor is now and what was typed
        const float deltaSeconds = frameDeltaSeconds();
        {
            F4CF_PERF_SCOPE("pointer");
            InputSource::get().update(inputTargets, deltaSeconds);
            controls::get().updateInput();
        }

        // the main context's frame, with every canvas's content in it, then the own context's beside it
        RenderFrame frame;
        frame.passes.push_back(buildPass(packed, display, deltaSeconds, true, viewer, frame.textureWrites));
        InputSource::get().afterFrame();
        if (!ownPacked.empty() && ensureOwnContext()) {
            F4CF_PERF_SCOPE("ownContext");
            ImGuiContext* main = ImGui::GetCurrentContext();
            ImGui::SetCurrentContext(_ownContext);
            frame.passes.push_back(buildPass(ownPacked, ownDisplay, deltaSeconds, false, viewer, frame.textureWrites));
            ImGui::SetCurrentContext(main);
        }

        Renderer::get().publish(std::move(frame));
    }
}
