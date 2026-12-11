#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "RenderUtils.h"

#ifdef ENABLE_FALLOUT_VR
#include "vr/render/StereoCamera.h"
#endif

namespace f4cf::render
{
    /**
     * What a draw callback is handed for the frame being drawn. The render target is the size of the
     * submitted eye texture: the target of the game's player-space pass for a layer under the game's
     * menus, the submitted texture itself for a debug layer (see DRAW_ORDER_DEBUG). FO4VR renders both
     * eyes into one double-wide target, so `width` spans both halves and world-space geometry reaches
     * its eye through `camera` plus the shader's clip/cull split (see StereoCameraConstants).
     */
    struct DrawFrame
    {
        ID3D11Device* device = nullptr;
        ID3D11DeviceContext* context = nullptr;
        ID3D11RenderTargetView* renderTarget = nullptr;
        float width = 0;
        float height = 0;
#ifdef ENABLE_FALLOUT_VR
        const StereoCameraConstants* camera = nullptr;
#endif

        /**
         * The engine's scene depth for this eye texture, READ-ONLY, or null when it could not be
         * captured (see SceneDepthCapture.h), and always null on flat. It is bound for the whole callback
         * list, so a callback opts IN to being occluded simply by using a depth-stencil state that tests,
         * and opts out by leaving DepthEnable FALSE - which is what every existing overlay already does.
         *
         * Test with `sceneDepthComparison`, not a guess: it is the comparison the engine drew the
         * world with, and the opposite sense hides exactly what should be visible.
         */
        ID3D11DepthStencilView* sceneDepth = nullptr;
        D3D11_COMPARISON_FUNC sceneDepthComparison = D3D11_COMPARISON_LESS;
    };

    /**
     * A draw callback. On VR, one below DRAW_ORDER_DEBUG is invoked inside the game's player-space pass, before the
     * game draws the Pip-Boy, the hands and its menus, so they are drawn over it; a frame that pass does not run, as
     * under a loading screen, does not draw it. A debug one is invoked from inside the Submit hook, on top of
     * everything, on whatever thread the game submits from. In FO4VR both are the game thread during play, and Submit
     * is the loading screen's own thread while one is up. The hook logs each thread it is called on once. Where the
     * pass cannot be hooked, every callback is invoked from Submit, over the game's menus.
     *
     * On flat, every callback, a debug one too, is invoked in the game's screen-space UI pass, into the target it has
     * bound (FlatDrawHost.cpp): over the HUD and the game's menus, and under the game's cursor while it shows. A frame
     * the pass does not run, as under a loading screen, does not draw it. The camera is VR-only and the scene depth
     * always null.
     *
     * Contract, and it is not negotiable:
     * - Never touch game-thread-owned state (nodes, forms, config). Snapshot it game-side and hand
     *   the snapshot over yourself; were Submit on another thread, reading node->world here would race the skeleton
     *   update.
     * - Never call into OpenVR. Two overlays both querying the runtime every frame double-drive
     *   vrclient; the engine's own matrices in DrawFrame::camera are there so nobody has to.
     * - Leave the pipeline as you found it only for what you bind beyond the shared save/restore
     *   (the host snapshots and restores the standard surface around the whole callback list).
     */
    using DrawCallback = std::function<void(const DrawFrame&)>;

    /**
     * Painter order for overlay draw callbacks: LOWER draws first and therefore ends up UNDERNEATH.
     *
     * Overlays are not depth-tested against each other, so whichever draws last wins the pixel. The
     * order has to be declared rather than inherited from registration order, because registration
     * is lazy - each overlay registers the first time it actually draws - which would otherwise make
     * the layering depend on which one the player happened to trigger first in a session.
     */
    // world-anchored hints (the activation sphere icons): under the panels, so an open panel is never painted over
    // by a hint that sits behind it
    inline constexpr int DRAW_ORDER_HINTS = 50;
    // the debug draw's layer under the panels (`debug::Layer::UnderPanels`): world views a panel works with, which it
    // stays readable over
    inline constexpr int DRAW_ORDER_DEBUG_UNDER_PANELS = 60;
    inline constexpr int DRAW_ORDER_PANELS = 100;
    // what points at the panels (the ray and mark of the ImGui pointer): over them
    inline constexpr int DRAW_ORDER_POINTERS = 150;
    inline constexpr int DRAW_ORDER_DEFAULT = 500;
    // deliberately last, i.e. on top: diagnostics must never end up hidden behind a mod's UI, nor the game's menus. Only
    // these draw at Submit; every order below draws in the game's player-space pass, under its menus
    inline constexpr int DRAW_ORDER_DEBUG = 900;

    /**
     * Handle returned by registerDrawCallback, used to flip that callback active/dormant.
     */
    using DrawCallbackId = std::uint32_t;

    inline constexpr DrawCallbackId INVALID_DRAW_CALLBACK = static_cast<DrawCallbackId>(-1);

    /**
     * Register a render-thread draw callback. Call once, from the game thread, before first use;
     * callbacks are never removed (see "never restore" in the hook docs). `name` shows up in logs
     * and `order` is the painter order above. A newly registered callback starts dormant - call
     * setDrawCallbackActive to make it draw.
     */
    DrawCallbackId registerDrawCallback(std::string name, DrawCallback callback, int order);

    void setDrawCallbackActive(DrawCallbackId id, bool active, bool readsSceneDepth = true);

    /**
     * Install the host if not already installed. On VR: the D3D resources and the OpenVR IVRCompositor::Submit vtable
     * hook. Idempotent and safe to call every frame from the game thread - each unavailable dependency (VR runtime, D3D
     * device, compositor) just retries - and it also drives the orphan-detection heartbeat, so an active consumer
     * should keep calling it. On flat: the framework's hidden menu, registered as F4CF_<mod name> and opened, and the
     * swap of CursorMenu's render condition.
     */
    bool ensureInstalled();

    bool isInstalled();
}
