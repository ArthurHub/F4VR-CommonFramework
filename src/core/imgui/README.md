# `core/imgui/` — Dear ImGui panels in the VR world

Namespace: `f4cf::imgui`

[Dear ImGui](https://github.com/ocornut/imgui) on world-space quads: sliders, plots, trees, tables and
text, placed in the world. Two ways in: [`UIImGuiPanel`](../../vr/imgui/UIImGuiPanel.h), a [`vrui`](../../vr/vrui/README.md)
element laid out like any other, and a raw [`Canvas`](ImGuiCanvas.h) you place yourself.

It draws through [`core/render/`](../render/README.md), so it shares its draw order, occlusion and threading
rules, and is drawn under the game's menus. The font is the framework's, so an ImGui panel and a
`vrui::UITextPanel` side by side read as one UI.

> Part of the [FO4 Common Framework](../../README.md) source tree.

## Files

| File | What it is |
| ---- | ---------- |
| [`UIImGuiPanel.h`](../../vr/imgui/UIImGuiPanel.h) | The vrui element a `Canvas` fills. Takes `vrui::UIPanelStyle` and the vrui sizing modes, in vrui units. |
| [`ImGuiCanvas.h`](ImGuiCanvas.h) | `Canvas`: one ImGui window, placed by a provider you write. Content, placement, curve, chrome, sizing, occlusion, dedicated. |
| [`ImGuiPointer.h`](../../vr/imgui/ImGuiPointer.h) | `imgui::pointer()`: a wand's ray as ImGui's mouse, its state and its `PointerStyle`. |
| [`ImGuiPointerLogic.h`](../../vr/imgui/ImGuiPointerLogic.h) | The pointer's logic, unit tested: ray and quad, the curved quad, which hand owns it, scrolling. |
| [`ImGuiKeyboard.h`](../../vr/imgui/ImGuiKeyboard.h) | `imgui::keyboard()`: the framework's VR keyboard while a text field is edited ([VR keyboard](../../../docs/tech/vr-keyboard.md)). |
| [`NumberField.h`](NumberField.h) | `imgui::setItemNumberField`: a text field tells the VR keyboard it takes a number, which shows its numeric page; both runtimes, nothing on flat. |
| [`InputSource.h`](InputSource.h) | Internal: what the canvases are used with, one side per runtime: the pointer, thumbstick and VR keyboard (`InputSourceVR.cpp`), or the game's cursor, mouse and keys (`InputSourceFlat.cpp`). |
| [`ImGuiWindowKeys.h`](ImGuiWindowKeys.h) | Internal: the game window's key messages to ImGui, while a canvas takes input, on both runtimes. |
| [`ImGuiCursorLogic.h`](../../flat/imgui/ImGuiCursorLogic.h) | Flat: the canvas under the cursor, unit tested. |
| [`CanvasGrip.h`](CanvasGrip.h) | Internal: the grips of a canvas's bottom corners that resize it, drawn and hit alike by flat's window and VR's panel; their hit test, unit tested, in [`CanvasGripLogic.h`](CanvasGripLogic.h). |
| [`CanvasWindowLogic.h`](../../flat/imgui/CanvasWindowLogic.h) | Flat: a window canvas's drag and place on the screen, unit tested; the API is [`CanvasWindow.h`](../../flat/imgui/CanvasWindow.h). |
| [`PanelResizeLogic.h`](../../vr/imgui/PanelResizeLogic.h) | VR: a panel's size from a drag of its corner, and how its middle moves so its top left corner stays, unit tested; the API is `UIImGuiPanel::setCornerResize`. |
| [`ImGuiKeyboardLogic.h`](../../vr/imgui/ImGuiKeyboardLogic.h) | The keyboard's logic, unit tested: its pages, the key a point hits, Shift, Caps, a held key's repeat, the strokes ImGui is given. |
| [`ImGuiTheme.h`](ImGuiTheme.h) | `Theme`: a mod's look in one value, for the controls, ImGui's style, the keyboard and a panel's edge. |
| [`PanelSurface.h`](PanelSurface.h) | `PanelSurface`: a mod's panel in the game and what stands in for it minimized, one side per runtime (`PanelSurfaceVR.cpp`, `PanelSurfaceFlat.cpp`); `PanelSettings` from the [Panel] keys ([A mod's panel](#a-mods-panel)). |
| [`FlatPlacement.h`](FlatPlacement.h) | A panel's window and badge on the flat screen from its config's shares, plain std, unit tested. |
| [`controls/`](controls/README.md) | The small controls of a panel, in one look: text, drawn marks and icons, frames, and the theme they are drawn in. |
| [`ImGuiImage.h`](ImGuiImage.h) | `imgui::image` and `imgui::addImage`: a `render::Texture` in a canvas, kept alive until drawn. |
| [`ImGuiSettings.h`](ImGuiSettings.h) | `setSupersample`, process-wide, and the range of the body font size. |
| [`ImGuiFonts.h`](ImGuiFonts.h) | The framework's font in ImGui, with its bold and italic faces: `imgui::canvasFont`. |
| [`ImGuiLayer.h`](ImGuiLayer.h) | Game thread: one ImGui frame for every visible canvas, cloned and published with their quads. |
| [`ImGuiRenderer.h`](ImGuiRenderer.h) | Render thread: rasterizes the frame into the atlas, then draws each canvas's slice as a world quad. |
| [`ImGuiTextures.h`](ImGuiTextures.h) | ImGui's font texture, created on the game thread, its new glyphs copied for the render thread. |

## A mod's panel

`imgui::PanelSurface` ([`PanelSurface.h`](PanelSurface.h)) is a mod's one ImGui panel in the game and what stands in
for it while it is minimized: in VR, a dedicated panel put in front of the player and left in the world, which the
move binding moves, and Restore and Exit under a title on the offhand wrist; on flat, a window the mouse moves and
resizes, at a scale of the screen's height, and a badge at the screen's top right. The mod keeps its own lifecycle,
when the panel opens, closes and is minimized, and the surface does the game's side of it, on the game thread.

```cpp
// in loadConfigInternal, which only reads values: the mod's defaults, the [Panel] keys over them
_panel = imgui::readPanelSettings(config, PANEL_DEFAULTS);
_panel.backBinding = getInputBindingValue(config, "Main", "kBackBinding", BACK_BINDING);

_surface.open({ .draw = [this] { _content.draw(); },
                  .wristTitle = "MY MOD",
                  .restorePressed = [this] { _restoreRequested = true; },
                  .exitPressed = [this] { _closeRequested = true; },
                  .drawBadge = [] { ImGui::TextUnformatted("MY MOD"); },
                  .windowChanged = [](const imgui::FlatPanelShares& shares) { imgui::savePanelWindow(g_config, shares); } },
    g_config.panel);
_surface.setPanelShown(false);       // minimized: the wrist buttons or the badge in its place
_surface.setMinimizedShown(true);
if (_surface.backPressed()) { stepBack(); }   // in the frame update
_surface.applyLook(g_config.panel);  // after the config changed, on the game thread
_surface.close();
```

- **The look** is the theme that is set ([Theme](#theme)): the mod sets its theme first, and `applyLook` gives the
  panel its edge, size, scale, place, curve and move binding, and the keyboard Back as its close binding.
- **The [Panel] keys** `readPanelSettings` reads, each over the mod's default and kept in its range: `fPanelWidth`,
  `fPanelHeight` (VR's layout in vrui units, at least `minWidth` and `minHeight`), `fScale`, `fDistance`, `fHeight`,
  `fTilt`, `fCurve`, `fRecenterDistance`, `kMoveBinding`, `fMoveSmoothing`, `kRecenterBinding`, and on flat
  `fScreenWidth`, `fScreenHeight`, `fScreenX`, `fScreenY` and `fTextSize`. A mod's TOML lists only those it lets the
  player tune. Back is the mod's own key, in `backBinding`; the recenter binding is the mod's to check, as it sees fit,
  and `recenter()` puts the panel in front of the player.
- **Walking away:** past `fRecenterDistance` the panel does what the mod's `PanelSettings::walkAway` says, once until the
  player is near it again: `Recenter` (the default) puts it in front of the player, `Minimize` calls
  `minimizePressed` and `Close` calls `exitPressed`, mid-frame as a press. The mod minimizes or closes as it does for
  its own buttons, and `setPanelShown(true)` puts the panel in front of the player again.
- **Presses come mid-frame:** a wrist button's while the UI manager goes over its elements, the content's while its
  frame is built. The mod does what they ask in its frame update.
- **VR:** with `panelResized`, the trigger on the panel's bottom right corner resizes it
  ([A panel the player resizes](#a-panel-the-player-resizes)), from `minWidth` by `minHeight` to `maxWidth` by
  `maxHeight`, which also keep the keys; the surface keeps the
  size it gives, and the mod writes it to `fPanelWidth` and `fPanelHeight`. `keyAwaited` true stops a resize.
- **Flat:** a drag of the window is kept and given to `windowChanged`, which writes it with `savePanelWindow`; the text
  size 1 draws the layout 1:1 on a 1080-pixel-high screen (`FLAT_TEXT_REFERENCE_SCREEN_HEIGHT`), larger on a higher
  one, whatever the panel's layout in VR, and the least window is `minWidth` by `minHeight`. `keyAwaited` true stops a drag and makes the
  gamepad's B a key and not Back, while a row waits for one. Back is Esc or B.
- **Flat, another menu over the panel:** a menu that takes the panel's input (the cursor, modal or pausing) calls
  `minimizePressed`, and `restorePressed` once that menu closes: any such menu, at any depth, as a message box, the
  console, DearModdingUI's menu or the stub menu of Fusion, whose overlay draws over every menu, but the pause menu and
  the main menu, which a panel opens over. While it is open, `setPanelShown(true)` keeps the panel hidden and calls
  `minimizePressed` again, but under another framework mod's panel: its input menu is at the same depth, so the panel
  shown last takes the input and the other minimizes, as their draw order is fixed and would leave the panel with the
  input under the other. Only for a mod that gives both and `drawBadge`, as the
  badge's placement is what watches the menu while the panel is hidden. The log names the menu.
- **Its elements** are named from the mod's name (`<Mod>_Panel`, `<Mod>_RestoreButton`, ...). The wrist icons are the
  template's `f4cf\vrui\restore.DDS` and `exit.DDS`.

## A panel in a vrui layout

```cpp
#include "vr/imgui/UIImGuiPanel.h"

auto readout = std::make_shared<imgui::UIImGuiPanel>("BeamReadout", 8.0f); // 8 vrui units wide
readout->setStyle(vrui::F4CF_PANEL_STYLE);
readout->setContent([this] {
    ImGui::Text("FOV: %.1f", beamFov());
    ImGui::ProgressBar(beamFade());
});
row->addElement(readout);
```

- **Sizing:** the constructors and `setMaxWidth` of a `vrui::UITextPanel`
  ([panel sizing](../../vr/vrui/README.md#panel-sizing)). Content measured by drawing it reaches the layout
  one frame late.
- **Resolution:** 48 pixels per unit (`CANVAS_PIXELS_PER_UNIT`) of the element's own size. The content
  is laid out at scale 1 and the quad is stretched with the layout, so in a container scaled 1.6 it is
  1.6x softer. `setSupersample` buys that back, for memory.
- **Not pressed by a finger:** its content is pixels. It is worked with a wand's ray, see
  [Interactive canvases](#interactive-canvases); buttons to touch go beside it, in vrui.
- **Not a `vrui::UIPanel`:** it takes the same style and sizing, but ImGui draws its chrome.
- **Hidden by the depth test** (`setOccluded`), not by the scene's draw order.

It lives here, not in `vr/vrui/`, so vrui doesn't depend on ImGui and it goes away with
`F4CF_WITH_IMGUI_UI`. A mod that creates no panel doesn't link it.

## A canvas placed by hand

For a quad that isn't a vrui element: on a node, a billboard, any transform.

```cpp
#include "core/imgui/ImGuiCanvas.h"

_canvas = std::make_unique<imgui::Canvas>("BeamTuning", 512, 320); // pixels in the shared atlas
_canvas->setContent([this] { ImGui::SliderFloat("FOV", &_fov, 10.0f, 120.0f); });
_canvas->setPlacement([this](imgui::CanvasPlacement& out) {
    out.transform = _node->world; // +X right, +Z up, faces along +Y
    out.worldWidth = 16.0f;
    out.worldHeight = 10.0f;
    return isOpen();              // false skips it this frame
});
```

- **Both callbacks run on the game thread.** The placement may read nodes and game state (never read
  `node->world` render side). The content runs inside the framework's `Begin`/`End` for the canvas, so
  it calls widgets only: no `Begin`/`End` of its own, no D3D.
- **Lifetime:** construct it and the framework pumps it; destroy it and it's gone. A hidden canvas
  (`setVisible(false)`) costs nothing, and its content doesn't run.
- **`setPixelSize`** is cheap at any time, as the atlas is repacked every frame, so a canvas that grows
  can keep its pixel density.
- **Padding and border** are the canvas's. A combo, popup or child window the content opens has ImGui's
  own.

## A canvas on the flat screen

On flat Fallout 4 a canvas is a rectangle of the screen, drawn in the game's UI pass
([render on flat](../render/README.md#on-flat)): over the HUD and the game's menus, under the cursor.

```cpp
_canvas = std::make_unique<imgui::Canvas>("BeamTuning", 600, 400); // also its size on the screen
_canvas->setContent([this] { ImGui::SliderFloat("FOV", &_fov, 10.0f, 120.0f); });
_canvas->setPlacement([this](imgui::CanvasPlacement& out) {
    const auto screen = render::screenSize();
    out.screenX = (static_cast<float>(screen.width) - 600.0f) * 0.5f; // its top-left corner, in screen pixels
    out.screenY = (static_cast<float>(screen.height) - 400.0f) * 0.5f;
    return isOpen();
});
```

- **Drawn 1:1** at a `screenScale` of 1, the default: one canvas pixel is one screen pixel, so its pixel size is its
  size on the screen. The corners are rounded to whole pixels, and the atlas is rasterized at `setSupersample`, 1 on
  flat, so the text is as sharp as the game's.
- **Placement:** `screenX`, `screenY` and `screenScale` in place of the world fields, which are VR-only. Occlusion and
  curving are VR's.
- **Its look:** `imgui::dressCanvas(*_canvas, theme)` gives it the theme's panel look, its edge, corner and padding
  from the theme's vrui units at `CANVAS_PIXELS_PER_UNIT`, as a VR panel of the same theme has them.
- **At any resolution:** a canvas laid out at one size takes a share of the screen by `screenScale`, which draws it
  at its pixel size times the scale, and `imgui::setSupersample` at the same scale rasterizes it at the screen's
  pixels, so its text stays sharp. Its layout is the same on every screen:

```cpp
const float scale = static_cast<float>(render::screenSize().height) * 0.66f / 768.0f; // 768: its pixel height
imgui::setSupersample(scale);
out.screenScale = scale; // in the placement
```

### Input on flat

An interactive canvas (`setInteractive(true)`) is used with the game's cursor, the mouse and the keys. The
content is written as on VR.

- **The input menu:** while an interactive canvas is shown, a menu of the framework's own,
  `F4CF_<mod name>_Input`, is open: the game shows its cursor and keeps the controls from the player, and the
  game runs on, unpaused. It is at the main menu's depth, opened after it and the pause menu, so a panel over
  either takes the input, and under a message box and the console. It is not opened under a loading screen.
- **What a canvas takes:** the cursor's place on the canvas under it (the one drawn last where canvases
  overlap), the left, right and middle buttons, the wheel, and the keys and typed text of the game's window.
  A press stays on its canvas until the button is released, so a slider drags past its edge.
- **The gamepad:** the right stick moves the game's cursor, as the mouse does, by the game's own
  `MenuCursor::SetCursorPos`, faster the further it is pushed; the left stick scrolls what the cursor is on, as VR's
  thumbstick does, and its push to a side steps the slider or choice under the cursor; A and RT are the left button,
  and X the right one. Every button is ImGui's gamepad key as well (`ImGuiKey_GamepadFaceUp` is Y), with ImGui's
  gamepad navigation off, so a control reads one with `ImGui::IsKeyPressed`; Y starts a
  [search field](controls/README.md#the-search-field)'s edit where its shortcut is on.
  `imgui::setGamepadCursor({ cursorSpeed, scrollSpeed })` (`flat/imgui/GamepadCursor.h`) sets the speeds at a full push: 0.8 of the screen's height a second and 50 lines a
  second unless a mod sets them. The game moves no cursor by a stick, as the queue's sticks are stopped. B is the
  mod's to read, as Esc is: `GameInput::GAMEPAD_B`.
- **What the game loses:** every button, typed character and thumbstick in its input queue is stopped while a
  canvas takes the input: no movement, no shooting, no Pip-Boy or console. A key pressed then stays stopped
  until it is released, so the game never sees only its release. Mouse moves go on, as they move the cursor.
- **Esc is the mod's Back:** ImGui never gets the Escape key. The mod reads Esc from
  [`game::GameInput`](../game/README.md) and calls `controls::get().back()` first, as for VR's Back binding:
  it closes an open list, then ends a text edit, before the mod closes its panel.
- **A menu above takes over:** while a menu that shows the cursor, is modal or pauses is above the input menu,
  the canvases stay shown and take no input, and nothing is stopped. The bar of button hints under a menu
  (`ButtonBarMenu`) is not one. The log says each time the canvases take the input or give it up, and why.
- **Two mods:** each framework mod opens its own input menu and stops the queue while its canvases take the
  input; two mods' interactive canvases shown at once both take it.

### A window on flat

`imgui::setWindow(canvas, window)`, in [`flat/imgui/CanvasWindow.h`](../../flat/imgui/CanvasWindow.h), makes an
interactive canvas a window the player moves and resizes with the mouse. The placement still says where it is; the
canvas hands the mod the rectangle a drag leaves, and the mod keeps it. Called again, it replaces the window.

```cpp
imgui::setWindow(*_canvas, { .minSize = { .width = 768.0f, .height = 480.0f },
    .onChanged = [this](const imgui::CanvasRect& rect) { keepWindowRect(rect); }, // screen pixels
    .dragsAllowed = [this] { return !isWaitingForKey(); } });
```

- **Move:** a left press on the canvas that no item takes (a gap between rows, a pane's background, the
  padding) moves it while the button is held. A press on an item, with a popup or dialog open, or while
  `dragsAllowed` says no, is the content's.
- **Resize:** a press on the grip of a bottom corner, in a square of `WINDOW_GRIP_HIT_PIXELS` (32). The grip fills
  the corner inside the border, along its curve, to `WINDOW_GRIP_PIXELS` (32) along each side and past the curve
  by the border at least, as Dear ImGui draws a window's: in the theme's `rule` color, in the `accent` while a press would take it or its drag lasts. The left grip keeps the right edge in place. The
  canvas's pixel size follows at the placement's `screenScale`, so a larger window has more room for its
  content at the same scale, laid out again each frame of the drag. An item over a grip takes the press first.
- **On the screen:** the canvas is drawn at least `minSize` (at the scale), at most the screen, and wholly on
  it, moved in from an edge it is past: also when its placement gives a place or size it can't take.
- **`onChanged`** runs on the game thread as the next frame starts after the button is let go, with the
  rectangle the canvas was drawn at, its width and height its pixel size times the scale. Until then the
  drag holds the canvas's place and size; after it, the placement gives them again, so the mod gives the
  kept rectangle from the callback on.

## Interactive canvases

`setInteractive(true)` makes a wand's ray the pointer: where it meets the canvas is ImGui's mouse, the
trigger its left button, the thumbstick its wheel. The content is written as for a screen.

```cpp
panel->setInteractive(true); // Canvas::setInteractive for a canvas placed by hand
panel->setContent([this] {
    if (ImGui::Button("Reset")) {
        reset();
    }
    ImGui::SliderFloat("FOV", &_fov, 10.0f, 120.0f);
});
```

- **Which hand:** one owns the pointer. A hand whose ray is alone on a canvas owns it. With both on, the
  hand that pressed a canvas last, the primary before either has. The owner keeps it while its trigger
  is held. `imgui::pointer().setHands` limits it to one hand.
- **Where the ray is:** from the wand's UI node (`primaryUIAttachNode`, `secondaryUIOffsetNode`), whose
  +Y is how the hand aims a weapon. By default it starts a little in front of the wand and points 18°
  above that aim and 5° inward, where the hand points. `rayOffset` is that placement, for the right
  hand, mirrored for the left.
- **What it meets:** a canvas from the front only, the nearest interactive one, but the keyboard before
  any other, as it is drawn over them. It passes through the rest, and through the world.
- **The game loses the wand** while its ray is on an interactive canvas: every button and axis, for each
  hand by its own ray (owner `ImGuiPointer`). A trigger pull fires no weapon. The mod's own
  `input::controllers()` reads still see it.
- **A press is held** until the trigger is released. It stays on its canvas while the ray slides off,
  following the ray on the canvas's plane (or [cylinder](#a-curved-panel)) up to a canvas's size past
  its edges, so a slider drags to its end. The wand stays hidden until the release, even when the
  canvas hides mid-press. The press ends when the trigger is back near rest.
- **A pull from outside is the game's:** a trigger already down when the ray arrives presses nothing,
  and the wand isn't hidden until it is released.
- **The thumbstick scrolls** what the pointer is on, a list, a child window or an open combo, faster the
  further it's pushed, up to `scrollSpeed` lines a second. A push more to the side scrolls nothing, so
  the content can take it. The player doesn't turn, as the wand is hidden.
- **What is drawn,** while the pointer is on a canvas: the owner's ray, up to a length, fading at both
  ends, and a disc where it meets the canvas, the same size at any distance. The other hand's ray, if on
  a canvas, is drawn at 0.3 opacity with no disc. Over the panels (`DRAW_ORDER_POINTERS`), never hidden
  by the world. A drawn ray means its wand is the UI's.
- **Game menus take over:** while one takes the controllers' input (`game::isGameMenuTakingInput`), the
  pointer is on no canvas. The canvases stay shown, under the menu.
- **State:** `imgui::pointer().state()` has the canvas, the position in its pixels, the hand, whether it
  presses, the ray, and whether ImGui uses the mouse (`io.WantCaptureMouse`).
  `UIImGuiPanel::isPointedAt()` is whether it's on that panel. It is updated when the ImGui frame is
  built, after the mod's frame: the content reads this frame's, `onFrameUpdate` the last one's.
- **Cost:** none for a canvas that isn't interactive. With no interactive canvas shown and no press
  held, nothing is read from the game.

### How the pointer looks

[`PointerStyle`](../../vr/imgui/ImGuiPointer.h); lengths in world units.

| Field | Default | What it is |
| ----- | ------- | ---------- |
| `rayOffset` | -2,3,-1; -18,0,-5 | The ray's place on the wand's UI node: position, then degrees around x, y, z |
| `drawn` | `true` | `false` draws nothing, for a mod that draws its own from `state()` |
| `rayColor` | 190,255,190,200 | The ray's color and opacity |
| `rayWidth` | 0.2 | |
| `rayMaxLength` | 25 | The ray ends there, or at the disc when the canvas is nearer |
| `rayFade` | 1 | The length it fades over at each end; 0 for none |
| `markColor` | 215,255,215,180 | The disc's color and opacity |
| `markSize` | 0.45 | The disc's radius, border included |
| `markBorderColor` | 215,255,215,100 | |
| `markBorderWidth` | 0.08 | The outer part of the radius; 0 for none |
| `scrollSpeed` | 30 | Lines a second at a full push; 0 for no scrolling |

```cpp
auto style = imgui::pointer().style();
style.rayColor = render::Color::rgba(10, 250, 120, 200);
imgui::pointer().setStyle(style);
```

The framework has no config keys for it. A mod that lets the player set them reads them itself
(`getColorValue`, `getTransformValue`) and calls `setStyle`.

## Text fields and the keyboard

A focused `ImGui::InputText` on an interactive canvas is typed into, with nothing to call: while ImGui edits
it, the framework shows its keyboard under the field's canvas, typed with the rays, both hands at once, on
every VR runtime. A physical keyboard types into it too, and on flat only that. See
[VR keyboard](../../../docs/tech/vr-keyboard.md).

- **Chinese, Japanese and Korean** are typed through the player's Windows IME: a composition's text is read from the IME
  in UTF-16 as it ends, and on flat the IME's windows are put at the field. Untested in the game. Exclusive fullscreen
  likely hides the IME's windows.
- **The game's message loop reads in the system's code page:** a character outside it, typed with a plain keyboard layout
  (Hebrew or Cyrillic on a Western Windows), arrives as `?`. Pasting (Ctrl+V) takes any text.

```cpp
imgui::keyboard().setCloseBinding(backBinding); // Back closes it, as its Done does
auto style = imgui::keyboard().style();
style.accent = render::Color::rgba(255, 180, 60);
imgui::keyboard().setStyle(style);
if (imgui::keyboard().isOpen()) { /* a field is edited: Back is the keyboard's */ }
```

- **Done** leaves the field with its text; **Enter** starts a new line of a multiline field. The line along
  the keyboard's top shows the field's text, a press on it puts the caret there, and Left and Right at its
  right move the caret.
- **Moved** with the world-move binding, as [a panel the player moves](#a-panel-the-player-moves); it keeps
  that place beside the canvas for the session, and follows the canvas.
- **A ray on it is the keyboard's:** what is behind it is not pointed at, and the wand is hidden from the game.
- **`KeyboardStyle`:** its width as a share of the field's canvas, its tilt, and its colors. The [theme](#theme)
  gives it its colors; a mod that wants its own sets them after `setTheme`.
- **A field that takes a number** has the numeric keyboard: the digits as a numpad's, 7 8 9 on top, on a smaller
  panel, with its point dimmed where the field takes no decimals and its minus where its range has no negative. The
  field tells it with `imgui::setItemNumberField` right after `ImGui::InputText`, in every frame it is drawn, as a
  controls [text input](controls/README.md#the-text-input) with a `number` does. ImGui's own number fields
  (`InputInt`, `InputFloat`, a field with `CharsDecimal` or `CharsScientific`) have it too, with both lit. The field's
  own filter still decides what it keeps.

```cpp
ImGui::InputText("##count", &_count, ImGuiInputTextFlags_CharsDecimal);
imgui::setItemNumberField({ .decimals = false, .min = 0.0, .max = 99.0 }); // no point, no minus
```

## Theme

`imgui::Theme` ([`ImGuiTheme.h`](ImGuiTheme.h)) is a mod's look in one value: the colors by role, the sizes, the
font sizes, the spacing scale, and a panel's edge, corner and padding in vrui units. Its defaults are the look of
the framework's UI mods' panels: the green of `vrui::F4CF_PANEL_STYLE`, with a glass (alpha 217) and an edge (border
0.08, corner 0.5, padding 0.3 units) heavier than a vrui panel's. A mod that sets no theme gets them; one with a
design of its own sets every field from it, so a default that changes later does not change that mod.

```cpp
controls::get().setTheme(myDesignTheme()); // nothing to call for the default theme
panel->setStyle(imgui::panelStyle(controls::get().theme())); // vr/imgui/ImGuiThemeVR.h
```

- **The controls** draw in it ([controls](controls/README.md#theme)).
- **ImGui's style** of the main context, every canvas but the keyboard's, is set from it (`applyTo`) over
  ImGui's dark style: its paddings and spacings are steps of the spacing scale, its colors the theme's roles,
  its font size the theme's `bodyFontSize`. Only those fields: one a mod sets by hand outside them stays.
- **The keyboard** takes its colors (`keyboardStyle(theme, base)`) as `setTheme` is called: its background is the glass, its
  edge, held keys and caret the accent, their text the color on the accent. Its key grays, width and tilt stay.
- **A panel's look** is `panelStyle(theme)`, which the mod gives its panel: the content and edge in the accent,
  the background the glass. It and `keyboardStyle` are VR's parts, free functions of
  [`ImGuiThemeVR.h`](../../vr/imgui/ImGuiThemeVR.h). A canvas on the flat screen takes the same look with
  `dressCanvas(canvas, theme)` ([a canvas on the flat screen](#a-canvas-on-the-flat-screen)).
- **The pointer** is not the theme's: a ray is the player's to set, in `PointerStyle`.
- **`themeFields()`** lists every field by its name and member, with a number's range, for code that reads or sets
  a theme field by field. `themeJson(theme)` is a theme as JSON, each field by its name, a color as `[r, g, b, a]`
  from 0 to 255 and a size as a number, and `themeWithFields(theme, fields)` sets such fields on a theme, or names
  the first that is no field, not in its shape, or out of its range: no size below 0, a control height or font size
  below 1, an opacity above 1, which ImGui cannot draw with.
- **Tuned live** with devbench's [`theme` action](../devbench/README.md): the fields it sets are drawn over the
  mod's theme, and stay over each theme the mod sets until its `reset`. `theme()` is the theme drawn, with them.

`setTheme` is called at any time, as a mod's config changes, and the next frame is drawn in it: the controls
read it as they draw, ImGui's style is set again before the frame begins, and the keyboard in the call. A
panel's edge follows as the mod gives the panel `panelStyle(theme)` again.

## Images

A [`render::Texture`](../render/README.md#images) in a canvas, loaded through the engine or made from
pixels:

```cpp
#include "core/imgui/ImGuiImage.h"

_icon = render::Texture::load("Data\\Textures\\MyMod\\icon.dds");
_picture = render::Texture::fromPixels("MyMod picture", width, height, rgba);

panel->setContent([this] {
    imgui::image(*_icon, ImVec2(64.0f, 64.0f));                       // as ImGui::Image
    imgui::addImage(ImGui::GetWindowDrawList(), *_picture, min, max); // as ImDrawList::AddImage
});
```

- **Use these, not `ImGui::Image`,** which takes a bare pointer nothing keeps alive for the render thread.
  The published frame holds the texture until drawn, so it can be dropped at any time.
- **Not ready yet, or missing:** draws nothing, and keeps its room.
- **Colors are the file's:** an sRGB view is encoded back, as the primitive renderer does.
- **Cost:** a draw per image; an sRGB one adds two pipeline state changes.

## A dedicated panel

The canvases share one 1024x1024 atlas, which is also ImGui's display: fine for several small panels.
A mod whose UI is one large panel makes it dedicated:

```cpp
panel->setDedicated(true); // Canvas::setDedicated for a canvas placed by hand
```

- **Its own texture,** of its size: 48 pixels per unit up to 4096 a side (~85 units,
  `MAX_DEDICATED_CANVAS_PIXEL_SIZE`), where an atlas panel is scaled down past ~21 units.
- **It is ImGui's display,** so ImGui places what the content opens against it: a combo near its bottom
  opens upward, a modal (`ImGui::BeginPopupModal`) is centered on it. In the atlas they're placed
  against the atlas, and what falls outside the canvas isn't shown.
- **The only ImGui panel:** while it's shown, the mod's other canvases aren't drawn and their content
  doesn't run. Of two shown, the first created wins. vrui elements and other mods aren't affected.
- **Cost:** its pixels times the supersample, on each side: 38x30 units at 1.5 is 2736x2160, ~24 MB. It
  is made again when the size changes, so one sized to its content is remade as the content resizes.
  No atlas is made for a mod with only a dedicated panel.

## A curved panel

A wide flat panel's sides are further away and turned from the player. A curved one is bent toward
them:

```cpp
panel->setCurveRadius(20.0f); // CanvasPlacement::curveRadius for a canvas placed by hand
```

- **The curve:** around a cylinder of that radius, its axis along the panel's height, in front of its
  middle. A panel as far from the player as its radius faces them everywhere. The radius is in vrui
  units and scales with the panel: one 120 units away at scale 6 takes 20.
- **What stays:** its middle, and its width along the curve, so the same pixels. Its sides come forward.
- **Range:** 0 is flat. Under the width over pi it is taken as that: at most half a cylinder.
- **The pointer** meets it where it's drawn, and a press that slides off follows the cylinder.
- **Drawn** as flat strips, one per 2° (29 for a panel as wide as its radius); laid out and rasterized
  flat.
- **Layout:** vrui lays it out flat, so it suits a panel that is a root alone; in a container its sides
  leave the row.
- **Tuning:** the [dev layout](../../vr/vrui/README.md#dev-layout)'s `Curve`.

## A panel the player moves

A panel in the world (`attachPresetToWorldAtHMD`) can be moved with the ray that works it. vrui moves
it; the mod sets the binding:

```cpp
panel->setInteractive(true);
vrui::uiManager().setWorldMoveBinding({ .hand = input::Hand::Any, .type = input::ActivationType::Press, .button = vr::k_EButton_Grip });
vrui::uiManager().attachPresetToWorldAtHMD(panel, 350.0f);
```

- **How:** point at it and work the binding on the hand that owns the pointer. It follows the hand
  around the point the ray met, level, until the button is released. The rest is in
  [vrui](../../vr/vrui/README.md#moving-a-world-ui).
- **The panel's part:** an interactive panel tells vrui each frame the pointer is on it, and where
  (`markPointedAt`). Only the owner's ray counts.
- **What moves:** the panel's root, with everything in it. A root attached to a hand or the HMD isn't
  moved.

## A panel the player resizes

An interactive panel of a fixed size can be resized with the trigger on the grip of its bottom right corner, which it
draws ([`UIImGuiPanel.h`](../../vr/imgui/UIImGuiPanel.h)):

```cpp
panel->setCornerResize({ .minWidth = 16.0f, .minHeight = 10.0f, .maxWidth = 55.0f, .maxHeight = 35.0f,
    .resizing = [this](float fromWidth, float fromHeight, float toWidth, float toHeight) { keepTopLeft(fromWidth, fromHeight, toWidth, toHeight); },
    .resized = [this](float width, float height) { keepSize(width, height); },  // vrui units
    .allowed = [this] { return !isWaitingForKey(); } });
```

- **The grip** is drawn as flat's window's ([A window on flat](#a-window-on-flat)), larger:
  `PANEL_GRIP_PIXELS` (38) along each side, in the theme's `rule` and in its `accent` while the pointer is on it or
  its drag lasts. A pull of the trigger takes it in a square of `PANEL_GRIP_HIT_PIXELS` (72), for the wand's shake,
  with the press's pulse. An item over the square, a popup or the VR keyboard open, or
  `allowed` saying no, leaves the pull to the content.
- **The drag:** the corner follows the pointer, which follows the ray up to a canvas's size past the edges, so a drag
  at most doubles the panel. The panel's size follows each frame, in whole layout pixels, from `minWidth` by
  `minHeight` to `maxWidth` by `maxHeight`, and at most the whole units its canvas may have (85 a side for a dedicated
  panel; a most of 0 is that), and its content is laid
  out again in it.
- **`resizing`** runs in the ImGui frame each time the size changes, with the size before and after. A panel in the
  world is moved there so its top left corner stays: `PanelSurface` moves the place vrui keeps it at
  (`setWorldPlace`), its middle along its curve, so a later recenter brings it back in front of the player.
- **`resized`** runs as the trigger is let go, with the size the drag left, which the owner keeps: a panel sized
  again later takes the owner's size.

## Sizes, pixels and legibility

| Knob | Scope | What it changes |
| ---- | ----- | --------------- |
| pixel size (`Canvas`) / vrui size (`UIImGuiPanel`) | per canvas | its pixels and its size in the world: how legible it is |
| the theme's `bodyFontSize` (21, 16 to 128) | process | how big text looks, not the layout; follows a new theme |
| `setSupersample` (1.5 in VR, 1 on flat; 0.5 to 4) | process | how finely it is rasterized; layout is always 1x |

- **The supersample is a setting:** it is read as each frame begins, and a change makes the textures again and
  bakes the glyphs again at the next frame, so it changes with a setting, not every frame.
- **Other text sizes:** `ImGui::PushFont(nullptr, size)`. ImGui rasterizes each size at the supersample,
  so every size is sharp.
- **Memory:** the atlas is 1024 times the supersample on each side, ~9 MB at 1.5, 16 MB at 2, made when
  the first canvas draws. Past the headset's resolution a larger factor shows nothing.

## Font

The framework's text font: the mod's `Data\Interface\<ModName>\<ModName>.ttf` when it ships a usable
one, Roboto Medium otherwise, from the same bytes `render::TextFont` draws. ImGui's own font is the last
resort, with a warning.

`imgui::canvasFont(FontStyle)` gives the bold and italic faces, to push or draw with at any size:

```cpp
ImGui::PushFont(imgui::canvasFont(imgui::FontStyle::Bold), 0.0f); // 0 keeps the current size
ImGui::TextUnformatted("Warning");
ImGui::PopFont();
```

A mod's faces are `<ModName>-Bold.ttf` and `<ModName>-Italic.ttf` beside its font
([`TextFont.h`](../render/TextFont.h)); one it doesn't ship is Roboto Black or Roboto Medium Italic.
Faces share a baseline only when their vertical metrics match, as one family's do.

**CJK** comes from Windows' fonts, as the overlay text's does ([render README](../render/README.md#text)): each face
takes Yu Gothic, Microsoft YaHei, Microsoft JhengHei and Malgun Gothic after its own font, in the order the language of
the mod's texts gives, scaled to its em. The bold face takes their bold files; the italic face their regular ones,
upright, as CJK has no italics. Nothing of them loads for text with no CJK: the first CJK character drawn loads them on
Windows' thread pool and is a blank one em wide meanwhile, and they are merged into the faces between frames once in,
which draws the faces' glyphs again once. Where the language is CJK they load as the canvas font does. A character
above U+FFFF, as a rare Extension B ideograph, doesn't draw: ImGui is built with 16-bit characters.

## How it is drawn

```
game thread (frame end)                         render side (the player-space pass)
──────────────────────────────────              ─────────────────────────────────
imgui::internal::onFrameEnd()                   draw callback (DRAW_ORDER_PANELS)
  ├─ resolve placements → world quads             ├─ write the glyphs ImGui added
  ├─ the pointer: a wand's ray on the quads       ├─ rasterize the frame into the atlas
  │    of the interactive canvases → ImGui's      ├─ group quads by occluded / on-top
  │    mouse, its ray and mark → their own        └─ composite each canvas's atlas slice
  │    layer over the panels, and the wand             as a world quad, back to front
  │    hidden from the game
  ├─ one ImGui frame, every visible canvas
  │    as its own window packed into the atlas
  ├─ measure each canvas's content
  ├─ ImGui's texture requests: the font
  │    texture created, new glyphs copied
  └─ clone the draw data + publish  ────────────►
```

- **One frame, one atlas:** each canvas is a window in its own sub-rect, drawn as one quad. The quads are
  sorted by occlusion group, so all canvases take two draws at most. A dedicated canvas is a frame of
  its own, into its own texture.
- **The framework's own canvas** (`Canvas::setOwnContext`, internal) is drawn in a second ImGui context,
  in a second frame after the first, into a texture of its own, so it shows beside a dedicated canvas
  and nothing it does reaches the first context: a text field there stays edited. It is the keyboard's: a
  ray on it is not ImGui's mouse, and each hand on it is told apart. The second context
  shares the first's font atlas, which the first updates as its frame begins, so it is drawn only in a
  frame the first drew, and the first's DX11 backend data, so the render thread draws either frame with
  either context current. Where the first frame's canvases overlap, the farther one is drawn first; the second
  frame, the keyboard, is drawn after them all, so no canvas of the mod covers it from any angle.
- **On flat,** the quads are rectangles in screen pixels, converted to the target's coordinates as they are
  drawn, one draw with no depth test and the same premultiplied blend.
- **Rasterized flat first,** because ImGui clips with 2D scissor rectangles (scrolling, child windows,
  tables), which have no meaning on a turned 3D quad.
- **The draw data is cloned** (`ImDrawList::CloneOutput`): the next `NewFrame` reuses ImGui's buffers,
  so reading them render side would be a use-after-free. A few KB a frame.
- **The font texture is made on the game thread** (`ImGuiTextures.cpp`). ImGui's DX11 backend would
  write it while drawing, on the render thread, while ImGui writes the same pixels for the next frame.
- **No depth writes:** canvases don't hide each other and are drawn back to front. They are hidden by
  the world by default ([occlusion](../render/README.md#occlusion-by-the-world)), except where the
  engine's depth can't be captured, so it is a preference, not a promise.
- **A snapshot** of the texture, for devbench's [`snapshot`](../devbench/README.md) action (`ImGuiSnapshot.cpp`):
  the render thread copies it after it draws a frame into it, and reads the copy once the GPU has made it,
  without waiting for the GPU. The caller waits on its own thread, and writes the PNG through WIC.
- **Nothing is registered until the first canvas exists,** so a mod with none pays nothing.

## Building without it

`F4CF_WITH_IMGUI_UI` (on by default) builds the layer; the vcpkg manifest pulls `imgui` 1.92.9 with the
`dx11-binding` and `win32-binding` features, which a mod's own `vcpkg.json` needs too, as vcpkg reads
the top-level manifest. With it off, `src/core/imgui/` isn't built and its headers aren't exposed, so code
using `f4cf::imgui` fails to compile rather than drawing nothing. The rest, the text font included,
still builds: `stb_truetype` is vendored for that reason.

The design follows the reference library's `knowledge-base/imgui_ui_overlay_architecture.md`.
