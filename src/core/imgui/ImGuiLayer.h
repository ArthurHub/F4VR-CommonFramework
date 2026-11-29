#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>

#include <imgui.h>

#include "ImGuiCanvas.h"
#include "ImGuiTextures.h"
#include "core/render/Texture.h"

namespace f4cf::imgui::internal
{
    /**
     * ImDrawData handed across the game/render thread boundary.
     *
     * ImGui's own draw data points into per-frame buffers that the next NewFrame() recycles, so a
     * render thread still reading last frame's lists while the game thread starts the next one is a
     * use-after-free. ImGui ships ImDrawList::CloneOutput() for exactly this: the clone owns its
     * vertex/index/command buffers, costing a few KB of memcpy per frame for canvas-sized UI.
     */
    struct ClonedDrawData
    {
        ClonedDrawData() = default;
        ~ClonedDrawData();

        ClonedDrawData(const ClonedDrawData&) = delete;
        ClonedDrawData& operator=(const ClonedDrawData&) = delete;

        /**
         * Deep-copy the context's current draw data into this holder.
         */
        void copyFrom(const ImDrawData& source);

        ImDrawData drawData{};

        // The views of the textures in the draw data, which names each by its pointer alone: the images, and
        // ImGui's font texture. Held here, a texture that is dropped is alive until the last frame that draws
        // it is drawn and let go.
        std::vector<render::TextureView> textures;
    };

    /**
     * One canvas's composited quad: four world-space corners (resolved game-side) and the sub-rect of
     * the frame's texture that holds its pixels. Every placement mode reduces to this, which is why
     * the renderer needs to know nothing about vrui, nodes or billboards. A curved canvas reduces to
     * several of them, side by side.
     */
    struct CanvasQuad
    {
        RE::NiPoint3 topLeft;
        RE::NiPoint3 topRight;
        RE::NiPoint3 bottomRight;
        RE::NiPoint3 bottomLeft;
        float u0 = 0;
        float v0 = 0;
        float u1 = 1;
        float v1 = 1;
        // distance to the viewer, for painter-order sorting (no depth write, so overlap is our job)
        float viewerDistance = 0;
        // whether the world may hide this canvas; quads are grouped by it so each group is one draw
        bool occluded = true;
    };

    /**
     * The texture an ImGui frame is rasterized into.
     */
    enum class PassTarget : std::uint8_t
    {
        // the atlas the canvases share
        Atlas,
        // the texture of a dedicated canvas, of that canvas's size
        Dedicated,
        // the texture of the canvas of the own context (Canvas::setOwnContext), of that canvas's size
        OwnContext,
    };

    /**
     * One ImGui frame of a published frame: the ImGui pixels to rasterize into a texture, plus where each
     * canvas's slice of that texture goes in the world.
     */
    struct FramePass
    {
        // shared, not unique: the render thread takes a reference under the publish mutex and draws
        // outside it, so publishing never blocks on a draw and a frame that misses a publish redraws
        // the last one instead of blinking
        std::shared_ptr<ClonedDrawData> drawData;
        std::vector<CanvasQuad> quads;

        // the texture the frame is rasterized into, and its size in texture pixels
        PassTarget target = PassTarget::Atlas;
        int textureWidth = 0;
        int textureHeight = 0;

        bool empty() const
        {
            return !drawData || quads.empty();
        }
    };

    /**
     * One published frame: the frame of the mod's canvases, then the frame of the own context's canvas when
     * one is shown beside them.
     */
    struct RenderFrame
    {
        std::vector<FramePass> passes;

        // The parts of ImGui's textures to write before the frame is drawn, in order. A frame that replaces
        // another before it is drawn takes the other's first.
        std::vector<TextureWrite> textureWrites;

        bool empty() const
        {
            return std::ranges::all_of(passes, &FramePass::empty);
        }
    };

    /**
     * The canvases and the ImGui contexts they are drawn in, on the game thread: each frame it builds the ImGui frames
     * of the canvases that are shown and hands them to the renderer. Made by the first canvas, which registers it as a
     * frame-end callback.
     */
    class Layer
    {
    public:
        static Layer& get();

        // Internal: Canvas's constructor and destructor, and the frame-end callback
        void registerCanvas(Canvas* canvas);
        void unregisterCanvas(Canvas* canvas);
        void onFrameEnd();

    private:
        /**
         * What a frame is laid out in and rasterized into: ImGui's display, in layout pixels, and the
         * texture behind it, which is larger by the atlas scale.
         */
        struct FrameDisplay
        {
            int width = 0;
            int height = 0;
            int textureWidth = 0;
            int textureHeight = 0;

            // the atlas, or one canvas whose texture is that canvas's own
            PassTarget target = PassTarget::Atlas;
        };

        /**
         * A canvas placed in a frame's display: its window's corner there, its placement, and its quad.
         */
        struct PackedCanvas
        {
            Canvas* canvas;
            int x;
            int y;
            CanvasPlacement placement;
            CanvasQuad quad;
        };

        Layer() = default;

        void latchAtlasScale();
        FrameDisplay atlasDisplay() const;
        FrameDisplay canvasDisplay(const Canvas& canvas, PassTarget target) const;
        bool ensureContext();
        bool ensureOwnContext();
        float frameDeltaSeconds();
        CanvasQuad buildQuad(const CanvasPlacement& placement, const FrameDisplay& display, int x, int y, int width, int height, const RE::NiPoint3& viewer, bool occluded) const;
        PackedCanvas packCanvas(Canvas* canvas, const CanvasPlacement& placement, const FrameDisplay& display, int x, int y, const RE::NiPoint3& viewer) const;
        static void drawCanvasWindow(const PackedCanvas& entry);
        FramePass buildPass(const std::vector<PackedCanvas>& packed, const FrameDisplay& display, float deltaSeconds, bool mainContext, const RE::NiPoint3& viewer,
            std::vector<TextureWrite>& textureWrites) const;

        // the canvases that exist, in the order they were made
        std::vector<Canvas*> _canvases;

        // The atlas texture's side and the scale from layout to texture pixels, fixed on the first
        // frame a canvas draws: the texture is built from them and ImGui rasterizes at the scale, so
        // they cannot follow a later setSupersample. The scale is taken from the whole-pixel texture
        // size rather than the requested factor, so the scaled frame lands exactly on what the quads'
        // UVs address.
        // A dedicated canvas, and the own context's canvas, are rasterized at the same scale, each into a texture
        // of its own.
        int _atlasTextureSize = 0;
        float _atlasScale = 1.0f;

        bool _contextReady = false;
        bool _loggedContextFailed = false;
        std::chrono::steady_clock::time_point _lastFrameTime;

        // the context of the canvas drawn beside the mod's canvases (Canvas::setOwnContext), made when first needed
        ImGuiContext* _ownContext = nullptr;
    };
}
