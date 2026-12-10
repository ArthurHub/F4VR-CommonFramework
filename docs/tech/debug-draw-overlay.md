# In-World Debug Draw Overlay (`f4cf::debug`)

Immediate-mode debug drawing for any framework mod: parametric wire primitives (line, point, arrow,
box, sphere, capsule, cone, axes, grid), raw polylines/meshes, screen-space HUD text, world-anchored
labels, and a "name: value" watch table — rendered on top of the VR view. API reference and usage
snippets: [`src/vr/debug/README.md`](../../src/vr/debug/README.md).

This doc records the design decisions, the rendering pipeline, the threading model, and the address
provenance. It is a generalization of ROCK's `DebugBodyOverlay` per the reference library's
`knowledge-base/debug_draw_overlay.md` (line-level citations below reference
`github-repos/gold/ROCK/src/physics-interaction/debug/DebugBodyOverlay.cpp`).

---

## 1. Rendering approach — why D3D11 + `Submit` hook, not scene-graph NIFs

| | **D3D11 + `Submit` hook** (chosen) | Scene-graph NIF (`f4cf::vrui` style) |
|---|---|---|
| Arbitrary topology (any polyline/mesh) | ✅ push verts to a buffer | ❌ needs procedural `BSGeometry` per shape |
| Screen-space HUD text + value watch | ✅ trivial (2D overlay + its own font) | ❌ Scaleform / font NIF, awkward |
| Depth occlusion (hidden behind walls) | ⚠️ needs the scene depth captured | ✅ free |
| Threading | render thread → needs handoff | game thread |
| Version-specific offsets | one (VR camera globals) | none |

For a general debug helper whose headline features are "any shape anywhere" + HUD text/watch, D3D
wins on the rows that matter and only concedes depth occlusion — which for debug drawing is usually
*wanted* (x-ray visibility of colliders/zones through geometry). The framework has since gained
occlusion anyway ([scene-depth capture](scene-depth-occlusion.md), used by the vrui panels and the
ImGui canvases); the debug overlay deliberately opts out of it.

## 2. Architecture

```
game thread (ModBase::onFrameUpdateSafe)                render thread (OpenVR compositor)
─────────────────────────────────────────               ─────────────────────────────────
DebugDraw::onFrameStart(config...)                      vrSubmitHook(eye, texture, ...)
  ├─ absorb config changes (master/channels/hotkey)       ├─ s_enabled atomic false → chain original
  ├─ clear last frame's command list                      └─ eye == Left:
  └─ re-emit unexpired sec>0 shapes                            ├─ snapshot frame (mutex)
                                                               ├─ beginFrame: save FULL D3D state
mod onFrameUpdate()                                            ├─ RTV over submitted texture (cached)
  └─ dd().sphere/cone/line/watch/... appends                   ├─ upload engine eye matrices (CB b0)
     (tessellated to line segments at call site)               ├─ draw color-runs of segments ×2 instanced
                                                               ├─ draw text quads (SDF font atlas)
DebugDraw::onFrameEnd()                                        ├─ endFrame: restore FULL D3D state
  ├─ lay out watch table as text rows                          └─ chain original Submit
  ├─ lazy renderer::ensureInstalled()
  └─ renderer::publish(move(frame))  ── mutex+atomic ──►
```

- **Producer** ([`src/vr/debug/DebugDraw.cpp`](../../src/vr/debug/DebugDraw.cpp)): every primitive is a
  thin tessellator emitting world-space line segments into this frame's list; text/labels/watch
  append text entries. `sec > 0` shapes are additionally retained (pre-tessellated) in a store and
  re-emitted each frame until expiry (timestamp compare — frame-rate independent). `point`/`sphere`/
  `box` accept a `distanceScaled` flag: the size (radius / half-extents) is multiplied by
  `distance-to-camera / reference` at tessellation time (`_cameraPos` captured from `HmdNode` in
  `onFrameStart`) so a marker holds a constant apparent size — the same constant-on-screen idea as
  billboard labels, but done on the game thread by adjusting the size, so it needs no renderer
  support. `capsule`/`cone` are excluded (a segment / a directional volume has no single scale
  anchor).
- **Consumer** ([`src/vr/render/PrimitiveDrawRenderer.cpp`](../../src/vr/render/PrimitiveDrawRenderer.cpp)):
  dumb — no lifetime logic; draws whatever frame was last published. Not debug-specific: it is the
  framework's generic line/glyph renderer, and the debug overlay is one layer registered on it.

## 3. Zero cost when unused (the lazy-hook contract)

- `DebugDraw::onFrameStart/onFrameEnd` (driven by `ModBase` around the mod's `onFrameUpdate`)
  early-return on one relaxed atomic read until the **first draw/watch call of the session**
  (`s_everUsed`). A mod that never draws pays two atomic reads per frame and installs **no hook**.
- On first actual content, `renderer::ensureInstalled()` lazily creates the shaders from their
  build-time bytecode and the D3D pipeline objects off the game's device, and patches the compositor vtable. Each unavailable
  dependency (device, compositor) just logs once and retries next frame.
- Once installed with nothing to draw, the Submit hook is one relaxed atomic read per call.
- When the overlay is disabled (core/config/hotkey/`setEnabled(false)`) appends are skipped at the call
  site behind a single pre-computed bool (`_appendActive`).

## 4. Rendering pipeline details (ported from ROCK, now shared)

All of this lives in [`src/core/render/`](../../src/core/render/README.md) rather than in the overlay: the
vrui panels, the ImGui canvases and the activation-sphere icons are layers on the same hook, so the
rules below are implemented once. The provenance is recorded here because the technique arrived with
this overlay.

- **Device/context** straight off `RE::BSGraphics::RendererData::GetSingleton()` (`device` @0x48,
  `context` @0x50) — no swapchain creation (ROCK :1142-1152).
- **Injection**: vtable index **5** (`Submit`) on the live `IVRCompositor`, same vtable-swap
  technique as `input::VRControllersSuppressor`. Draw on `Eye_Left` only — FO4VR submits one
  double-wide texture; the shader's clip/cull split carries both halves (ROCK :2591-2628).
- **Camera**: the engine's own per-eye column-major view-projection + posAdjust are borrowed each
  draw, so game-world input coordinates project exactly where the game drew that frame — no OpenVR
  pose math, HMD pose already baked in (ROCK :981-1002). Address in §6.
- **Stereo instancing**: every draw is instanced ×2; `SV_InstanceID` selects the eye matrix, X is
  packed into the correct half via `eyeOffsetScale` and clipped at the seam via `SV_ClipDistance0`
  (ROCK :239-280).
- **State save/restore is mandatory**: `beginFrame`/`endFrame` snapshot and restore VS/PS (+ class
  instances), input layout, topology, rasterizer, depth-stencil, blend, RTVs, DSV, viewports, and
  vertex/index buffers. We draw in the middle of the game's pipeline; a missed field visibly
  corrupts the frame (ROCK :1187-1231).
- **Line batching**: each vertex carries its color, so the renderer uploads one dynamic VB and
  issues one `DrawInstanced` for all the segments.
- **Text**: a real typeface (the embedded Roboto Medium, or the mod's own TTF) rasterized into a
  signed-distance-field atlas, so glyphs stay sharp at any size, distance or angle. ROCK's
  self-contained 5×7 bitmap font (one quad per lit pixel; ROCK :2129-2314) was the original and was
  replaced when the same renderer had to draw UI panels. The overlay uses three of the four
  placements `render::TextPlacement` offers. **Screen HUD** (`text()`): quads in clip space,
  duplicated into both eye halves. **World-anchored screen text** (the watch table): the anchor is
  CPU-projected per eye and the glyph quads laid out in screen space at that spot (`TextAlign`
  left/center/right). **World billboard** (`label()`): the glyphs are emitted as *world-space* quads
  on a viewer-facing plane (from the frame's `viewerPosition`) and drawn through the **stereo
  geometry shader** — so a label shares the shapes' exact projection/depth, stays welded to its world
  point, tilts with the world (not screen-upright), and scales with distance. This is why a `label()`
  does not appear to rotate as you move your head the way flat screen text does.
- **RTV cache**: the RTV over the submitted texture is cached keyed by texture pointer + desc — the
  texture is stable frame-to-frame (ROCK :1167-1185).
- ROCK's second hook (`write_call<5>` at `0xD844BC` on the render path) is intentionally **not**
  ported — in ROCK it only chains the original; the draw lives entirely in the Submit hook, and the
  producer side here is driven from `MainLoopHook` instead.

## 5. What was stripped vs. added relative to ROCK

**Stripped** (physics-specific): `extractBody()` hknp world-walking + offset table, convex-hull
decode + GPU shape cache, all `BodyOverlayRole`/`AxisOverlayRole`/marker/skeleton role enums and
their per-role color tables.

**Added**: the public immediate-mode API + `polyline`/`mesh` raw hatch, the game-thread persistence
store (`sec > 0`), channels + config toggles + in-headset hotkey, the `watch()` table, and
`havokToGame()` / `nodeAxes()` / `nodeBounds()` conveniences.

## 6. Address provenance (VR 1.2.72)

| Address | What | Where kept | Source |
|---|---|---|---|
| `0x6235AC8` | VR render camera globals block | FO4-CommonLib's `RE::VRRenderCamera` (`VRRenderCamera.h`) | ROCK `DebugBodyOverlay.cpp:983`, `knowledge-base/debug_draw_overlay.md` §5.3 |
| `+0x25D0` | → camera data block pointer | `RE::VRRenderCamera::detail::CAMERA_DATA` | same |
| camera `+0xD0` / `+0x2E0` | eye 0 / eye 1 view-projection 4×4 | `GetEyeViewProjection(eye)` | same |
| `+0x2590` / `+0x25A0` | eye 0 / eye 1 posAdjust float3 | `GetEyePosAdjust(eye)` | same |
| vtable idx 5 | `IVRCompositor::Submit` | `vr/render/SubmitHook.cpp` | ROCK `DebugBodyOverlay.cpp:2614`, OpenVR ABI |

This is the overlay's **only** version-specific game address. If overlay geometry reads as garbage
after a game/runtime change, suspect it first.

## 7. Gotchas & limitations

1. **On top by design** — the debug layer is registered un-occluded, so shapes draw through walls and
   through any mod UI (`DRAW_ORDER_DEBUG`, last in the painter order). The framework *can* occlude an
   overlay now — see [scene-depth capture](scene-depth-occlusion.md) — but a diagnostic hidden behind
   the thing you are diagnosing is worse than useless.
2. **Game thread only for draws.** The render side never touches game state; the producer side is
   not thread-safe by design.
3. **Budgets**: 64k line vertices / 128k text vertices per frame; over-budget appends are dropped
   with a rate-limited log — a runaway loop degrades, never crashes.
4. **VR only** — on flat Fallout 4 the overlay logs once and stays inert.
5. **Hook lifetime**: the vtable patch is never removed (process-lifetime, like the input-suppression
   hook). The original `Submit` is always chained.
6. **Font coverage** is whatever the loaded typeface has; a character it lacks draws as `?`. A mod's
   own font file is not bounds-checked as it is parsed, so a damaged one can crash the game rather
   than be rejected.
7. **Screen-space HUD is cropped in VR.** `text()` draws into the eye render target's raw pixels; the
   corners are cropped by the lens, so corner HUDs are *not visible in-headset*. The **watch table is
   world-anchored** to avoid this: by default a point in front of the HMD (`defaultHudAnchor()` —
   `HUD_FORWARD_DIST` along the look axis, then offset along the HMD's local up/right per the
   `sDebugDrawHudPlacement` config: `center` / `center-{left,right}` / `center-top{,-left,-right}`,
   bottom row `HUD_BOTTOM_FRACTION` below centre, top row `HUD_TOP_FRACTION` above), or an explicit
   `watchAnchor()` / `watchAnchorNode()` (e.g. offhand controller = wrist display). Both give correct
   stereo depth for free. Plain `text()` is really only useful on flat FO4 or a mirror/2D capture. The
   head local axes are `rotate.Transpose() * (0,1,0)` forward / `(0,0,1)` up / `(1,0,0)` right — if the
   default HUD lands off-centre, adjust those in `defaultHudAnchor()`. The table is laid out on the
   game thread (`layoutWatchTable()`) as two columns measured with `render::measureText` at
   `TEXT_PIXELS_PER_SIZE` — the font is proportional, so tabs or space padding can't align it — with
   rows grouped under a header per channel. The columns hang off the gap between them, placed per
   side (after the widest name for the left placements, on the anchor when centred, before the widest
   recent value for the right placements) so the table keeps a clean edge on its side of the view and
   never slides as values change width. The HUD rides `HmdNode`, so it tracks head yaw/pitch/roll; that's fine for a head-locked
   readout, and world `label()`s use the billboard path instead when a truly world-stuck tag is needed.

## 8. Configuration

`[Debug]` config keys provided by `ConfigBase` for every mod (hot-reloadable):
`bDebugDrawEnabled` (master, default on), `aDebugDrawDisabledChannels` (an array of channel names),
`kDebugDrawToggleBinding` (in-headset toggle, a [binding table](../input-binding.md#the-binding)).
Runtime equivalents: `setEnabled()`, `setChannelEnabled()`.
