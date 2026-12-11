# `core/imgui/controls/` — the small controls of an ImGui panel in VR

Namespace: `f4cf::imgui::controls`

What a panel's controls are drawn with, in one look: text, drawn marks and icons, frames, buttons and dialogs, the
slider, the stepper, the dropdown with its list, the text input, the search field, a list's rows and headings, the
controls with their label in a row, a tree's rows, and a panel's title bar, panes and footer. A panel on a
[canvas](../README.md) builds its rows and controls from them, so two mods' panels read as one UI. They draw into the
current ImGui window, inside a canvas's content.

> Part of the [FO4 Common Framework](../../../README.md) source tree.

## Files

| File | What it is |
| ---- | ---------- |
| [`Controls.h`](Controls.h) | `controls::get()`: the theme, its colors packed for ImGui, the `Tone` of a value, the thumbstick, Back, the press pulse, and what a control holds from frame to frame. |
| [`Text.h`](Text.h) | One line of text cut with an ellipsis, a text with a suffix, underlined ranges, and `TextPiece`s wrapped as one text. |
| [`TextRange.h`](TextRange.h) | `TextRange` and `TextAlign`, plain std, so game-free code that finds or lays out text has them without ImGui. |
| [`Marks.h`](Marks.h) | The warning, error and info marks, the dot, the check, the Reset and Undo icons, and the arrows. |
| [`Buttons.h`](Buttons.h) | `button` in its `ButtonLook` (primary, secondary, quiet, danger, destructive), `iconButton`, and the switcher, which only draws. |
| [`Dialogs.h`](Dialogs.h) | `beginDialog`, a modal dialog in the middle of the display, its `dialogTitle` with its tone's mark, `dialogText` and `dialogHighlight`, `dialogButtons` along its bottom, and `beginRowPopup`, the popup that opens on a row. |
| [`Icons.h`](Icons.h) | `drawIcon`: the drawn icons as one set, a button's and the panel's, each scaled from its design box. |
| [`Choices.h`](Choices.h) | The stepper, the dropdown's box, and the list of options a dropdown opens, with its suffixes, header line and action entry. |
| [`Sliders.h`](Sliders.h) | The slider: a track between step arrows and the box of its value, dragged by the trigger and stepped by the arrows and the thumbstick. |
| [`TextInputs.h`](TextInputs.h) | The text input: ImGui's field in a control's box, typed on the framework's keyboard, written as it is left or as it is typed. |
| [`SearchFields.h`](SearchFields.h) | The search field: the magnifier, a placeholder or the query typed live, how many match, and Clear. |
| [`TextSearch.h`](TextSearch.h) | What a search field's query matches: `SearchQuery`, `FoldedName`, `matches` and the `matchRanges` to underline, plain std, with case, accents and CJK folded. |
| [`Frames.h`](Frames.h) | A control's box and frame, outlines, a button's frame and ring, the step button, the selected bar, a row's look under the ray, a section's line, a tag, and where a popup opens. |
| [`Rows.h`](Rows.h) | A row as wide as the rows of its list, the row of a heading that folds, the folding heading with its counts, a section's heading with a rule, and a long list's rows clipped to those shown. |
| [`Labelled.h`](Labelled.h) | A control with its label in a row, in one call: the switcher, slider, stepper, dropdown, text input, button and a shown value, and the label alone. |
| [`Tree.h`](Tree.h) | A tree's row, set in by its level, with its arrow, name, tag, dot and count, selected or disabled, and the row of a group of its nodes. |
| [`TitleBars.h`](TitleBars.h) | A panel's title bar: breadcrumbs that shorten to fit, and buttons at the right. |
| [`Footers.h`](Footers.h) | A panel's footer: a rule, its buttons at the right, and the room of a help line at their left; `drawHelpText`, the help line's text fitted in that room. |
| [`Panes.h`](Panes.h) | A panel body's panes: the navigation pane, a plate with a header that stays and rows that scroll, the gap or splitter between, and the content's pane beside it. |
| [`Targets.h`](Targets.h) | `controls::targets()`: where the last frame's buttons, options and a mod's rows were, and how far its lists were scrolled, for devbench. |

## Theme

The controls draw in the [`imgui::Theme`](../README.md#theme): its colors by role (accent, muted, track, hover,
pressed, glow, rule, frame border, the warning and error tones with the text on each, the popup and the scrim behind
a dialog, the glass, the plate of a navigation pane, an important button), the control's height, the frame's rounding
and border, the popup's rounding, the detail font size, a slider's grab, and the spacing scale. Its defaults are the
look of the framework's UI mods' panels, in the green of `vrui::F4CF_PANEL_STYLE`. Sizes are in the canvas's pixels.

```cpp
#include "core/imgui/controls/Controls.h"

namespace controls = imgui::controls;

auto theme = controls::get().theme();
theme.accent = render::Color::rgba(255, 180, 60);
controls::get().setTheme(theme);
```

- `setTheme` replaces all of it, packs its colors once, gives the keyboard its colors, and has ImGui's style set from
  it as the next frame begins. `colors()` has the colors as ImGui's `ImU32`. The controls read both as they draw, so
  the next frame is in a new theme, with a slider's drag or an open list kept.
- A test's own ImGui context gets the theme's style with `applyImGuiStyle()`, before its first frame.
- devbench's `theme` action sets fields over the mod's theme (`overrideTheme`, internal), which stay over each
  `setTheme` until its `reset` (`clearThemeOverride`). `theme()` is the theme drawn, with those fields.
- **Gaps** inside a control and between its parts are steps of the theme's spacing scale (`space1` to `space6`): a
  list is padded `space2` with `space1` between its options, a dialog padded `space6`, a tree's level set in `space4`.
  The four a caller lines up with are functions of the theme: `headingTextInset()`, `sliderValuePadding()`,
  `textInputPadding()` and `treeIndent()`. A slider's grab is the theme's `grabWidth` and `grabRounding`, as high as
  `controlHeight` less `space2`.
- What stays a constant is the size of a drawn part or of one control's design: the marks, arrows and icons, a
  switcher's cell, a dialog's width, a tag's line, the tree's arrow column, and the timings.
- A `Tone` picks a value's colors: `Normal` the accent, `Warning` and `Error` their own. `tone(t)` gives the color and
  the color of a text on its fill. A frame of the `Error` tone has an outline in the error color.
- The marks, icons and arrows have the sizes of their design (`MARK_WIDTH`, `ARROW_SIZE`, ...), and the color of their
  role: the icons and arrows the accent, Undo the warning, each mark its own. A function that takes a color draws in it.

## Drawing

```cpp
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Text.h"

const auto box = controls::controlBox(left, top, width);
controls::drawFrame(box, invalid ? controls::Tone::Error : controls::Tone::Normal);
controls::drawTextIn(box, "Medium", controls::get().colors().accent, 0.5f);
```

- **Current font:** text is drawn in ImGui's current font and size; a `TextPiece` may name its own face and size.
- **Wrapped text:** `drawWrappedText` sets a paragraph of pieces in a width by its align; `countTextLines` and
  `drawTextPieces` lay out pieces a line of the current size apart, the last line cut with an ellipsis. A
  `TextPiece` with a `mark` is that mark, with the room of a space after it. `paragraph(text)` is a wrapped text as an
  item at the cursor, ImGui's `TextWrapped` by these rules. Lines break after spaces and between Chinese and Japanese
  characters, with kinsoku keeping `。` or `」` off a line's start (`common::nextLineBreak`); a CJK word too long for a
  line, as Korean's, is cut between its letters, and a longer word of other scripts is a line by itself. ImGui's own
  `PushTextWrapPos` wrap knows none of this, so wrapped text goes through these.
- **Disabled:** inside `ImGui::BeginDisabled`, the frames, marks and `drawText` are faded. A `TextPiece` is drawn in
  its color as given, so a caller passes `ImGui::GetColorU32(color)` for a faded piece.
- **Popups:** `popupTop` places a popup under its box, over it, or at the bottom of its window, never above its top.
- **A result's mark:** `ResultMark` keeps a row's last result as the mark after its label, from `Marks.h`: `set` it
  as a run returns (Info done, Warning refused, Error failed), `follow` the ray over the row each frame, and give
  `mark()` to the row. The info mark goes once the ray leaves the row after being on it; a warning or an error stays
  until the next result.

## Icons

```cpp
#include "core/imgui/controls/Icons.h"

controls::drawIcon(controls::Icon::Cross, box.GetCenter(), controls::get().colors().accent);
controls::drawIcon(controls::Icon::Gear, ImVec2(left + 10.0f, middle), color, 20.0f);
```

- **One set:** Search, Cross (Close, Clear), Minimize and Vibrate (a haptic's Play: a dot with arcs going out), and the
  icons of a button: Play, Stop, Bolt, Target, Check, Window, External, Link, Gear, Import, Export, Copy, Eye, Hand,
  Sound, Pin, Refresh, Trash, Star and StarFilled (a favorite's, off and on). `Marks.h` keeps the marks, the arrows, Reset and Undo.
- **`size`** is the box it is drawn in, `ICON_SIZE` (24) unless given. Each icon is drawn from the box it is designed
  in (`iconDesignBox`), strokes too: Search, Cross, Minimize and Vibrate in 24 with `ICON_THICKNESS` strokes, a
  button's icons in 20 with strokes of 2 and round ends, so a button's icon is as designed at 20 and a fifth larger at
  24. A sharp join, as the eye's tips, reaches a little past the box.
- Inside `ImGui::BeginDisabled` it is faded; an opaque stroke of a button's icon has round ends, a faded one square.

## Buttons and dialogs

```cpp
#include "core/imgui/controls/Dialogs.h"

if (controls::button("Save", box, controls::ButtonLook::Primary)) { save(); }

if (controls::beginDialog("##delete", asked, controls::Tone::Error)) {
    controls::dialogTitle("Delete the preset?", controls::Tone::Error);
    controls::dialogText("This deletes the preset:");
    controls::dialogHighlight("Night vision", controls::Tone::Error);
    const std::array buttons{ controls::DialogButton{ .label = "Delete", .look = controls::ButtonLook::Danger },
        controls::DialogButton{ .label = "Cancel" } };
    std::array<ImRect, 2> boxes;
    const int pressed = controls::dialogButtons(buttons, boxes);
    if (pressed >= 0) { ImGui::CloseCurrentPopup(); }
    ImGui::EndPopup();
}
```

- **A press** is ImGui's: a button returns `true` as the trigger is released on it, and never inside `BeginDisabled`.
  The caller gives the press its pulse.
- **The looks:** `Danger` is a solid error fill, only for the verb of a dangerous confirmation. `Destructive` is an
  action that cannot be undone and asks first: outlined in the error color, with the look under the ray while the ray
  is on it, and a solid error fill with the text on it while pressed, as the error's text on the pressed fill is too
  faint. A row's button (`labelledAction`, `labelledButton`) looks the same in the `Error` tone.
- **A dialog** is open while `asked` is true and closes as it turns false, as after Back. Its border is in its tone's
  color, and it draws its own popup background, rounding and scrim, so it looks the same in a panel of any ImGui style.
- **A warning dialog** has the `Error` tone (or `Warning`): `dialogTitle` puts the tone's mark before the title, and
  `dialogHighlight` sets what it warns of on a line of its own, set in, in a tone's color (`Warning`, amber, beside the
  red of `Error`, keeps it apart from the warning itself). Its confirming button is
  `ButtonLook::Danger`, and Cancel is quiet.
- **Boxes:** a control is given its box, or `dialogButtons` fills `boxes`, so the caller can record where each one is
  (for devbench).
- **The switcher** only draws: an off and an on cell with the one of its value marked in its tone. The row it is in
  takes the press.
- **A row's popup**, as an editor that opens on a row: `beginRowPopup(id, row, width, height)` places a popup of that
  size centered on the row as far as the window lets it, under or over the row as `popupTop` places it, padded
  `space4` and outlined in the accent. The caller opens it with `ImGui::OpenPopupEx(id)` and ends it with
  `ImGui::EndPopup()` when it returns true.

## The slider

```cpp
#include "core/imgui/controls/Sliders.h"

const controls::SliderRange range{ .min = 0.0f, .max = 100.0f, .step = 1.0f };
const auto id = ImGui::GetID("Volume");
const controls::SliderRow row{ .pointed = ImGui::IsItemHovered(), .started = ImGui::IsItemActivated(), .held = ImGui::IsItemActive(),
    .pressed = ImGui::IsItemDeactivated() && ImGui::IsItemHovered() };
const auto edit = controls::sliderEdit(id, right, top, row, _volume, range, {}, { .number = { .decimals = false } });
if (edit.write) { _volume = edit.value; }
const auto text = controls::fitValueText(std::format("{:.0f} %", edit.value), std::format("{:.0f}", edit.value));
controls::drawSlider(id, right, top, row, edit.value, range, controls::Tone::Normal, text);
```

- **The row is the press:** the caller's item, often its whole row, takes the trigger; the slider reads from the
  pointer's place whether a pull is on its track or an arrow. `sliderEdit` comes first, so the caller writes the value
  and draws it in the look that gives.
- **A drag** follows the ray until the trigger is let go, also beside the track, and `edit.write` is true only then,
  so a store writes once. A pull on the grab itself does not move it.
- **A step arrow** steps as it is pulled, again after 0.4 s and then faster while it is held on the arrow. From a value
  between two steps, as a typed one, the first step goes to the step on its side.
- **Typing a value:** a press that starts and ends on the value's box (`row.pressed`) edits the number on a
  [text input](#the-text-input) in the box, all of it selected, and Enter, Done or a press beside it writes it, put in
  the range; Back or Escape writes nothing. `SliderTyping` is on by default: `enabled` off turns it off, `snap` puts a
  typed value on its nearest step (else it stays between two), and `number` is what the box takes, an
  `imgui::NumberField`: with decimals or not, and with no range of its own the slider's. A caller that shows
  the value in other units than it keeps, as a percentage, gives `text`, the number the edit starts with, and
  `value`, the value a typed text is, or none to refuse it, and the range typed in as `number`'s; by default they are
  the plain number. While the ray is on
  the box, it has a button's look under the ray and `edit.valuePointed` is true, for a help line.
- **The thumbstick** of the pointing hand steps the slider whose row the ray is on, once the ray is there 0.3 s. A
  push that began with the ray elsewhere steps nothing until it is let go. On flat the gamepad's left stick does the
  same for the cursor. The framework's layer reads it each frame:
  the mod passes nothing.
- **`edit.pulse`** says the hand gets its feedback: a pull took hold of the slider, a step changed it, or a press
  started typing. The caller plays it, with its own other press feedback.
- **Back:** `controls::get().back()` ends a drag or a typed value with nothing written and returns whether it did, so
  the caller's Back does nothing else. `controls::get().reset()` forgets what the controls hold as a panel shows another page.
- **State** is kept by the `ImGuiID` given, in `controls::get()`, from one frame to the next: the framework's layer
  begins and ends the controls' frame around every canvas's content.
- **The value's text:** `fitValueText` gives the text with its unit in the current size, else in the detail size, else
  the number alone, with `withUnit` false so the caller can say the unit elsewhere.

## The stepper and the dropdown

```cpp
#include "core/imgui/controls/Choices.h"

const controls::ChoiceRow row{ .pointed = ImGui::IsItemHovered(), .held = ImGui::IsItemActive(), .pressed = ImGui::IsItemDeactivated() && ImGui::IsItemHovered() };
if (const auto picked = controls::stepperEdit(right, top, row, _quality, QUALITIES.size())) { _quality = *picked; }
controls::drawStepper(right, top, row, QUALITIES[*_quality], controls::Tone::Normal, _quality, QUALITIES.size());

const auto listId = ImGui::GetID("list");
if (row.pressed) { ImGui::OpenPopupEx(listId); }
controls::drawDropdown(box, QUALITIES[*_quality], {}, controls::Tone::Normal, controls::get().isListOpen());
const auto drawn = controls::drawList(listId, box, QUALITIES, _quality);
if (drawn.picked) { _quality = *drawn.picked; }
```

- **A stepper's press:** its buttons go to the option before and after and stop at the ends; a press elsewhere on its
  row goes to the option after, from the last to the first. With no option chosen the one after is the first, and the
  one before is the last where `noneStepsBackToLast`. The thumbstick of the pointing hand steps the stepper whose row
  the ray is on once for each push.
- **A dropdown** only draws its box; the caller opens its list with `ImGui::OpenPopupEx` on a press of its row.
- **The list** is a popup at the box, under it or over it as `popupTop` places it, showing at most
  `LIST_MAX_OPTIONS` before it scrolls, from the chosen option as it opens. A press on an option picks it and closes
  it. `ListExtras` gives each option a muted suffix, a muted detail at its right (as a count) and a lead in the room of
  its mark (as a load-order index; a list with leads has no check), a rule after an option that sets the ones
  before it apart, a line over the options that stays as they scroll, and an action entry under a rule, which is the
  place after the options. A decoration draws more of each option. A dropdown's box takes a `detail` too, muted at its
  right before the arrow, as the chosen option's count.
- **What it gives back:** `ListDrawn` has the option picked and the one under the ray, each option's box with the
  action's last, and the scroll of the options, so the caller can record them (for devbench).
- **Back:** `controls::get().back()` closes the open list as the next frame begins, with nothing picked, after a
  drag in its order. It closes the list and what opened over it, and not a popup it is in, as an editor.
  `controls::get().reset()` forgets what the controls hold and closes an open list, and `closePopups()` closes every
  popup but a modal one, as a panel shows another page.

## The text input

```cpp
#include "core/imgui/controls/TextInputs.h"

const auto id = ImGui::GetID("Name");
const auto box = controls::controlBox(right - 392.0f, top, 392.0f);
const auto edit = controls::textEdit(id, box, rowPressed, _name, { .maxLength = 32 });
if (edit.write) { _name = *edit.write; }
if (!controls::get().isTextEdited(id)) { controls::drawTextInput(box, _name, controls::Tone::Normal); }
```

- **A press starts the edit:** ImGui's field takes it from the next frame, with the caret at the end, or all its
  text selected with `selectAll`, so the first key replaces it, and the
  framework's [keyboard](../README.md#text-fields-and-the-keyboard) is shown for it. `textEdit` is called in every
  frame, also while its box is scrolled out of sight: a frame that does not draw it ends the edit with nothing written.
- **When it writes:** as the field is left by the keyboard's Done, Enter or a press beside it, with a text other than
  the one it started with. A `live` one writes each change as it is typed, as a search's query. A physical keyboard's
  Escape writes nothing; ImGui gives its field back the text it started with, which a live one does not write, so the
  typed text stays.
- **What it takes:** `number`, an `imgui::NumberField`, keeps only the characters of a number: the digits, a point
  where it takes decimals, and a minus where its range takes a negative. It tells the VR keyboard so, which shows its
  numeric page ([Text fields and the keyboard](../README.md#text-fields-and-the-keyboard)). `maxLength` cuts
  the text at that many UTF-8 characters as it is typed or pasted, with the count at the right of the box (`12 / 32`).
- **The look:** a framed one is a control's frame with an accent outline while edited, and `drawTextInput` draws it
  idle in a tone. A bare one (`TextLook{ .framed = false, .padding = 0.0f }`) is only the field, in a box whose look
  its caller draws, as a search field's.
- **Back:** `controls::get().back()` ends the edit with nothing more written as the next frame begins, after a drag and
  a list in its order; `endTextEdit()` does so for a text set by other means. `reset()` keeps the edit, as a search in
  a header outlives the page; a field that is not drawn any more ends it.
- **`edit.pulse`** is for the press that starts it; the keyboard ticks each key itself.

## The search field

```cpp
#include "core/imgui/controls/SearchFields.h"

const auto drawn = controls::searchField("search", pos, width, _query, { .placeholder = "Search 11 mods", .count = _matches });
if (drawn.write) { _query = *drawn.write; }
if (drawn.cleared) { _query.clear(); }
```

- **The look:** `SEARCH_FIELD_HEIGHT` high, a control's track and outline, the magnifier, then the `placeholder` in the
  detail size while the query is empty and not edited, or the query, then the `count` in the detail size and Clear
  with its cross while there is a query. Under the ray it has a row's hover, and its magnifier and placeholder the
  accent; edited, its outline is the accent.
- **The caller keeps the query:** a press edits it on a live, bare [text input](#the-text-input), whose id is
  `ImGui::GetID(id)`, so `get().isTextEdited(ImGui::GetID(id))` says it is edited. `write` is the query as it is typed;
  `cleared` is Clear, after which the caller empties it, and which ends an edit. Back ends the edit and keeps the
  query, as does a physical keyboard's Escape.
- **`shortcut`** makes Ctrl+F, or the gamepad's Y (ImGui's `ImGuiKey_GamepadFaceUp`), start the edit as a press does,
  for flat, where a physical keyboard types. It is passed over while a text input takes the typing, a popup or a list is
  open, or a slider is dragged, and gives no `pulse`. The caller turns it off while its own state takes the keys, as a
  row that waits for a key.
- **`pointed`** and **`clearPointed`** say where the ray is, for a help line; **`pulse`** is for a press that started
  the edit or cleared.

### Matching the query

```cpp
#include "core/imgui/controls/TextSearch.h"

const controls::SearchQuery query(_query);
const std::vector context{ controls::FoldedName(mod.name), controls::FoldedName(page.name) };
if (controls::matches(query, controls::FoldedName(row.name), context)) {
    found = controls::matchRanges(query, row.name);   // the row's label underlines them
}
```

Plain std, so game-free code that searches has it without ImGui.

- **A query** is its words, folded to lower case without accents, for Latin, Greek and Cyrillic, and split at spaces
  and punctuation. A query with no word matches nothing. `text()` is the text as typed, for a page that hands the
  search on to an action.
- **A word matches** the start of a word of a name, or, for a word of Chinese, Japanese or Korean, which write no space
  between words, anywhere in it. `matches` is true when every word of the query matches the name or a name of its
  `context`, the names it is under, and at least one matches the name itself.
- **`FoldedName`** is a name folded once, for a long list that is matched again as the query changes; `match` gives
  where a word of the query is in it. Two compare by their folded text alone (`==`, `<=>`), so a list finds the names a
  search can't tell apart ("Café" and "cafe") and sorts as it folds, by code point.
- **`matchRanges`** gives the name's own bytes each word matched, in their order, for the `found` ranges a row's
  label, a heading or a tree's row underlines. A word that matches only the context has none.

## Rows and headings

```cpp
#include "core/imgui/controls/Rows.h"

controls::sectionHeading("Display", ImGui::GetCursorScreenPos().x + controls::rowWidth());

const auto pos = ImGui::GetCursorScreenPos();
const auto row = controls::addRow(true);
if (row.shown) { controls::drawText(pos.x + controls::headingTextInset(), pos.x + controls::rowWidth(), pos.y, 48.0f, color, "Quality"); }

const auto at = ImGui::GetCursorScreenPos();
const auto heading = controls::addFoldingRow("Advanced", _advancedFolded);
const std::array counts{ controls::MarkedCount{ .mark = controls::CountMark::Error, .text = "1 invalid", .color = controls::get().colors().error } };
if (heading.shown) { controls::drawFoldingHeading("Advanced", at, controls::rowWidth(), _advancedFolded, counts); }

controls::clippedRows(items.size(), [&](const std::size_t index) {
    controls::labelledValue(items[index].name, items[index].formId);
}, _editedItem);
```

- **A row** is as high as a control and as wide as `rowWidth()`: the window's width without the room of its scroll
  bar, so it does not change as the scroll bar shows, and without the indent of a section it is in. `addRow` adds it
  at the cursor and gives `Row{shown, pointed, started, held, pressed}`; a pressable one has the look of a row under
  the ray. A row that is not `shown` is scrolled out of the list: its caller draws nothing of it.
- **A folding heading:** `addFoldingRow(id, folded)` is a pressable row whose press flips `folded`, which the caller
  keeps, so it can fold or open a section by other means too. `drawFoldingHeading` draws the heading in it: the arrow,
  the text in the muted color, or in a mark's color after the error or warning mark, and a rule to the right edge,
  ended by its `MarkedCount`s in the detail size, as what a folded section hides; `CountMark::None` is a count
  alone, as how many rows it holds.
- **A section's heading:** `sectionHeading` is its muted text and a rule that ends at the edge given, where the rows
  end, not in the room of the scroll bar. It is ImGui's separator text in the controls' look, in any ImGui style. It
  is its text with 8 px above and below, or as high as the `height` given, as a row's height for a heading in a row's
  place.
- **Text** in a row and a heading starts `headingTextInset()` in, so the headings and the rows' texts line up. The
  ranges `found` of a heading's text are underlined, as a search's matches.
- **A long list:** a page adds every row, also one scrolled out, which draws nothing; that holds for a mod's settings
  and not for every item of the game. `clippedRows(count, drawRow, keep)` calls `drawRow` only for the rows the window
  shows, with ImGui's list clipper over rows of a control's height and the spacing between them, so the scroll bar is
  that of all of them. Each call adds exactly one row, as `addRow` or a labelled control does. `keep` is a row drawn in
  its place while scrolled out too, as one whose text is edited, which `textEdit` needs.

## Controls with their label

```cpp
#include "core/imgui/controls/Labelled.h"

controls::labelledSwitcher("Enabled", _enabled);  // Off and On are the framework's texts; a mod's own: labelledSwitcher(label, on, row, "No", "Yes")
if (controls::labelledSlider("Distance", _distance, { .min = 0.0f, .max = 10.0f, .step = 0.5f }, { .decimals = 1, .unit = " m" })) { save(); }
controls::labelledDropdown("Quality", _quality, qualityNames, { .mark = controls::Mark::Warning, .tone = controls::Tone::Warning });
if (ImGui::IsItemHovered()) { helpLine = "How fine the shadows are."; }
if (controls::labelledButton("Cache", "Clear", {}, controls::Icon::Trash)) { clearCache(); }
// an amount over round stops, its button in the value's place saying it ("Add 25"); a long press types an exact one
const auto add = controls::labelledAction("Stimpak", _stop, { .stops = STOPS, .buttonText = addText, .exact = true });
if (add.amount) { addItem(*add.amount); }
controls::labelledValue("Version", version);
```

For a plain page, one call adds a row, edits its value and draws it with its label. A page whose rows draw a look of
their own between the edit and the draw, as a pending value, builds them from the controls under these instead.

- **A row** is `addRow(true)`: the label `headingTextInset()` in, cut with an ellipsis before its `mark`, and the
  control at the row's right in `CONTROL_COLUMN_WIDTH`, which a slider with its value's box, a stepper, a dropdown and
  a text input each fill; a switcher, a button and a value are as wide as they are. `Labelled` gives the row its
  mark, the `tone` of its value, `disabled`, the ranges of its label a search `found`, which are underlined, and `dot`,
  the amber dot after its label while its value is changed, and a `tag` after them, a short word as "Not discovered"
  for which the label is cut so it shows. Its `slot` keeps room at the row's right for a mod's own
  control there, as a reset or a favorite's star: the row's control stands before it, a press that starts in it is not
  the row's, and the ray on it does not point the control, so the mod presses and draws what is in it. Its `key`
  is its ID and its target's key, as a setting's id, where the label alone would not do.
- **It returns whether the value changed** in this frame, and has written it: a switcher and a stepper as they are
  pressed, a slider as its drag is let go or a step moves it, a dropdown as an option is picked, a text as its edit
  ends (or as it is typed, `live`). `labelledButton` returns its press: the whole row presses it.
- **The ID** is the label's, or the `key`'s, in ImGui's ID stack, so two rows of one label need a key or `ImGui::PushID`. The row is the last
  item: `ImGui::IsItemHovered()` says the ray is on it, as for a help line.
- **`labelledSlider`'s text** is the value with `SliderText`'s `decimals` and its `unit`, or the whole text its
  `format` writes, as a time "21:14" or a stop's value for a slider over a list's places. It is written each frame
  from the value shown, so a drag shows it before it is let go, and goes to the detail size where it is too wide. A
  press on its box types a value, rounded to its `decimals` (whole for none); `typed` off, or a `format`, turns that off.
- **`labelledDropdown`** takes the list's `ListExtras` (each option's count in `details`, `leads`, a rule), shows the
  chosen option's detail in its closed box and its text without the leading spaces that indent it in the list, and
  writes the option the ray is on in the open list to `pointed`, where given, for a help line.
- **`labelledAction`** is an action's row: with `stops`, a slider over them fills the column with the action's button
  in its value's place, the button's text saying the amount (`buttonText`), its frame and text in the row's tone (the
  `Error` tone for a destructive action, as the `Destructive` look) and its text in the detail size
  where the body size does not fit; with none, the button stands alone in the value's place and a press anywhere on the
  row is its, or with `wholeRow` off only a press on the button. Such a plain row may have a second button (`secondText`), as wide, before it, as Discover before Go: a
  press that starts and ends on it is its own (`second`), not the row's, and `onSecond` says the ray is on it, for a
  help line; it is a `button` target, `<the row's key>/<its text>`. With `secondWhileDisabled`, the second button stays
  enabled and undimmed on a disabled row, as Remove on a bookmark whose Go cannot run. With `mainDisabled`, only the
  main button is dimmed and pressed by nothing, a press on the row included, while the label, the second button and the
  slot stay enabled, as Attach on the mod attached now beside its Add loose; with `secondDisabled`, only the second
  button is, as Stop beside Start on a quest that does not run. A `detail` is a short text drawn muted in the
  detail size before the buttons, or the slider, the label cut before it so it always shows, as when a save was made
  ("6 Dec 09:41") beside its Load. A press on the button returns the amount; with `exact`, one held `LONG_PRESS_SECONDS` types an exact
  amount instead, the button a whole-number field until Done returns it. While it is typed, `typing` is true and the
  caller draws the row also scrolled out, as for `labelledText`. The slider's place among the stops is the caller's.
- **`labelledText`** is called for a row scrolled out too, as `textEdit` needs; a dropdown's list is drawn while it is
  open, also with its row scrolled out.
- **`drawRowLabel`** is the label alone, for a mod's own row. It returns the width it drew.
- **The pulse:** each asks for the press pulse where the control under it reports one (see below), and a disabled row
  is not pressed. Each row that is shown is a `target::ROW` by its label, or its `key`.

### The press pulse

A labelled control returns only its change, so it asks `controls::get().pulse()` for its press's pulse instead. The
layer plays it on the pointing hand after the frame, once however often it was asked, so the controls call no game and
a test reads `pulsed()`. `setPressPulse(pattern)` sets it, `Tick`, the lightest, until a mod sets another, or none.
A mod calls `pulse()` for its own presses too. The controls that report `pulse` to their caller still do, and play
nothing themselves: which press gets a pulse there stays the caller's rule.

## The tree's rows

```cpp
#include "core/imgui/controls/Tree.h"

ImGui::PushID(index);
const auto drawn = controls::treeRow({ .name = node.name, .level = level, .arrow = node.children.empty() ? controls::TreeArrow::None
    : open ? controls::TreeArrow::Open : controls::TreeArrow::Closed, .selected = index == _selected }, width);
if (drawn.pressed) { _selected = index; }
ImGui::PopID();

if (controls::treeGroupRow("Weapons", weapons.size(), _weaponsOpen, false, width).pressed) { _weaponsOpen = !_weaponsOpen; }
```

- **Only the row:** the caller walks its nodes, keeps which are open and selected, and gives each row its level and
  arrow; a row is the last item, so the caller takes its rect (for devbench). Each row needs its own ID, as
  `ImGui::PushID` of its node gives.
- **The look:** the name is set in `treeIndent()` for each level, up to `TREE_MAX_INDENT_LEVEL`, after an arrow column
  every row keeps, so the names of a level line up. The selected row is the selected bar, any other a row under the
  ray. A `tag` is a small outlined word at the row's right, a `count` in the detail size before it, and the `dot`
  follows the name, which ends in an ellipsis before all of them. The ranges `found` of the name are underlined.
- **`show`** scrolls a selected row into view where it is not whole in the shown rows, as after it is selected by
  other means.
- **A disabled row** is faded, with its arrow right, and has the look of a row under the ray, so a help shown for it is
  seen to be its; it is never pressed.
- **A group row** is muted: its arrow, its name, a rule, and the count of its nodes. A press is the caller's to open or
  close it.

## The title bar

```cpp
#include "core/imgui/controls/TitleBars.h"

const std::array crumbs{ controls::Crumb{ .text = "Menu" }, controls::Crumb{ .text = mod.name },
    controls::Crumb{ .text = page.name, .look = controls::CrumbLook::Current } };
const std::array buttons{ controls::TitleButton{ .name = "Close", .icon = controls::Icon::Cross },
    controls::TitleButton{ .name = "Help", .text = "?", .highlightText = firstRun ? "Help" : "" } };
const auto drawn = controls::titleBar({ .crumbs = crumbs, .buttons = buttons });
if (drawn.pressedCrumb) { goTo(*drawn.pressedCrumb); }
```

- **The buttons** are from the bar's right edge, each an icon button as high as a control with its `icon` or its
  `text`. One with a `highlightText` stands out, as a Help a new player has to find: wider, with both texts in the
  important color, outlined, with a ring while pressed.
- **The crumbs** are in the theme's `titleFontSize`, with `»` between them. A `Link` is pressed, the `Current` one is
  not, and a `Selected` one is a solid accent fill. They shorten to fit before the buttons: with more than one after
  the second, the ones between the second and the last become one `…`, which is not pressed; then the second shortens,
  down to two control heights, unless it does not `shorten` and others follow it; the last ends in an ellipsis. The
  first is never shortened. The `suffix` is said after the last crumb, dimmer, as " (filtered)".
- A rule in the theme's `rule` ends the bar, which takes its `height`. It returns the places of a pressed crumb, a
  pressed button and the button the ray is on; crumbs and buttons are targets, `crumb` by their text and `titleButton`
  by their name.

## The footer

```cpp
#include "core/imgui/controls/Footers.h"

const std::array buttons{ controls::FooterButton{ .label = "Discard", .disabled = !dirty },
    controls::FooterButton{ .label = "Save", .look = controls::ButtonLook::Primary, .disabled = !dirty || invalid } };
const auto drawn = controls::footer(pos, buttons);
if (drawn.pressed == 1) { save(); }
const std::array help{ controls::TextPiece{ .text = "Beam width: ", .color = colors.accent },
    controls::TextPiece{ .text = row.help, .color = colors.muted } };
controls::drawHelpText(help, drawn.left);
```

- **The buttons** are `button`s at the footer's right in their order, the last `space2` inside the right edge, `space3`
  apart, `buttonWidth` wide and in the middle of its `height`. A disabled one is drawn so and is not pressed.
- A rule in the theme's `rule` is over the footer, which is as wide as the room left and takes its `height` from `pos`.
  It returns the place of the pressed button, -1 for none, and `left`, the room from `space4` in to `space3` before the
  first button, as high as the footer, for the caller's help line.
- **`drawHelpText`** draws a help line's [pieces](#drawing) in a room, as `left`: wrapped to its width in up to two
  lines of the current size, the body's, or, for a text that needs more, up to three in the theme's `detailFontSize`,
  the last cut with an ellipsis, in the middle of the room's height. What the line says, its marks and colors, is the
  caller's. It returns the box the text takes, empty for no words.

## Panes

```cpp
#include "core/imgui/controls/Panes.h"

if (controls::beginNavPane("Nav", NAV_WIDTH, height)) {
    const auto pos = ImGui::GetCursorScreenPos();
    controls::searchField("search", pos, controls::navRowWidth(NAV_WIDTH), _query);
    ImGui::Dummy(ImVec2(controls::navRowWidth(NAV_WIDTH), controls::SEARCH_FIELD_HEIGHT));
    if (controls::beginNavRows("NavRows", NAV_WIDTH, _showTop)) { drawRows(controls::navRowWidth(NAV_WIDTH)); }
    controls::endNavRows();
}
controls::endNavPane();
// the gap between the panes; draggable, it drags the navigation pane's width
const auto split = controls::paneSplitter("Split", _navWidth, MIN_NAV_WIDTH, MAX_NAV_WIDTH, height, onFlat);
_navWidth = split.width;
if (split.released) { keepNavWidth(_navWidth); }
if (controls::beginContentPane("Content", height, pageChanged ? std::optional(0.0f) : std::nullopt)) { drawPage(); }
controls::endContentPane();
```

- **A navigation pane** is a child of the theme's `plate`, padded `space2`, its rows `space1` apart. The caller draws
  its header at the cursor and gives it its room with `ImGui::Dummy`; its rows scroll under it in `beginNavRows`,
  wider than a row by the room of the selected bar's tip and the scroll bar, so a row is `navRowWidth(paneWidth)`
  whether or not the scroll bar shows. `showTop` scrolls them to their top.
- **The content's pane** fills the width left on its line. `scrollTo` sets its scroll in that frame: 0 as its page is
  another, or a place kept for a page.
- **Each `end` is called whether or not its `begin` returned true**, as ImGui's `EndChild`. It records the scroll as a
  target's area: `target::TREE_AREA` and `target::PAGE_AREA` unless given another.
- **The gap between the panes** is `paneSplitter`, `space4` wide and as high as the panes, after the navigation
  pane and before the content's pane. A `draggable` one is a splitter: a press on it drags the navigation pane's
  width from the width it had then by the cursor's travel, between the least and the most, with a line in the
  `accent` in its middle while the cursor is on it or the drag lasts. It returns the width, which the caller gives
  the navigation pane each frame, and `released` in the frame the drag is let go, when the caller keeps it. One
  that is not draggable is only the gap, and returns the width it is given.

## Targets

```cpp
#include "core/imgui/controls/Targets.h"

controls::targets().add("setting", setting.id, rowBox);
controls::targets().add("tree", mod.name, rowBox, pagePath);
controls::targets().addScroll("page");
```

Where a panel's targets were in its last frame, which devbench's [`targets` action](../../devbench/README.md) tells,
so a test with the controllers asks for a button or a row by a key it knows and points at it.

- **Recording** is off until devbench's first `targets` call, so a game with no test pays one check a target.
- **A target** is a `kind` and a `key`, both texts, and a `path` where its key alone does not tell it, with its rect:
  the part its window shows, in the canvas's pixels from its top left, the space `pointer().state()` is in. One its
  window does not show, as a row scrolled away, is not kept. A **scroll** is an `area`, how far its list is scrolled
  and how far it can be: `addScroll(area)` of the window drawn, or with the two a list in its own window gives.
- **The controls record themselves:** `button`, and each of `dialogButtons`, as `target::BUTTON` by its label;
  `drawList`'s options as `target::OPTION` by their text, its action entry by its own, and its scroll as
  `target::LIST_AREA`; `searchField` as `target::SEARCH`, `Field` while it is not edited and `Clear` while there is a
  query; `titleBar`'s crumbs as `target::CRUMB` by their text and its buttons as `target::TITLE_BUTTON` by their name;
  the [controls with their label](#controls-with-their-label) their rows as `target::ROW` by their label;
  the [panes](#panes) their scrolls, as `target::TREE_AREA` and `target::PAGE_AREA` or the areas they are given.
- **A mod records** a row whose key is its own, by kinds it names and documents: a setting's row by its id, a tree's
  row by its node and path, a section by its text.
- Each frame drops the last one's, as the controls' frame begins, and the layer gives each canvas its top left before
  its content. With two panels at once, a target does not say which canvas it is in.
