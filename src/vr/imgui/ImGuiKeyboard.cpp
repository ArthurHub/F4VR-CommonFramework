#include "ImGuiKeyboard.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <format>
#include <numbers>

#include <imgui.h>
#include <imgui_internal.h>

#include "UIImGuiPanel.h"
#include "core/common/MatrixUtils.h"
#include "core/common/Texts.h"
#include "core/imgui/ImGuiFonts.h"
#include "core/imgui/NumberField.h"
#include "vr/input/VRControllersHaptic.h"
#include "vr/vrui/UIManager.h"

namespace f4cf::imgui
{
    namespace
    {
        using common::MatrixUtils;
        using internal::EditKey;
        using internal::KeyAction;
        using internal::KeyboardKey;
        using internal::PointerTarget;

        // the keyboard's panel, in vrui units: its canvas is 48 pixels a unit, and it is scaled to its width beside
        // the canvas of the field
        constexpr float WIDTH_UNITS = 24.0f;
        constexpr float HEIGHT_UNITS = 10.0f;

        // the numeric keyboard's panel, at the same scale: its keys are as tall as the full one's, its digits wider
        constexpr float NUMERIC_WIDTH_UNITS = 12.0f;
        constexpr float NUMERIC_HEIGHT_UNITS = 8.5f;

        // its parts, as shares of the full keyboard's canvas's width, the numeric one's too: the margin around the keys
        // and the gap between them
        constexpr float MARGIN_SHARE = 0.02f;
        constexpr float GAP_SHARE = 0.008f;

        // the keys' rounding and the text's size, as shares of a key's height
        constexpr float KEY_ROUNDING_SHARE = 0.15f;
        constexpr float KEY_TEXT_SHARE = 0.45f;
        constexpr float WORD_TEXT_SHARE = 0.32f;

        // where it is put at the canvas of the field until the player moves it, as shares of that canvas's width: the
        // gap between its top and the canvas's bottom, negative as its top is over the canvas's bottom, and how much
        // nearer the player than the canvas's plane it is, so it is in front of the canvas where they overlap, also
        // moved over it. Much nearer, it comes down to the hands, which point at its back from under it. Tuned in the
        // headset
        constexpr float DEFAULT_GAP_SHARE = -0.14f;
        constexpr float DEFAULT_NEAR_SHARE = 0.08f;

        // the keyboard's border, in vrui units
        constexpr float BORDER_UNITS = 0.06f;
        constexpr float CORNER_UNITS = 0.4f;

        /**
         * The text field ImGui edits: the active item, when it is a text field that is not read-only.
         */
        ImGuiInputTextState* editedField()
        {
            const ImGuiContext* context = ImGui::GetCurrentContext();
            ImGuiInputTextState* field = context ? ImGui::GetInputTextState(context->ActiveId) : nullptr;
            return field && !(field->Flags & ImGuiInputTextFlags_ReadOnly) ? field : nullptr;
        }

        std::string_view fieldText(const ImGuiInputTextState& field)
        {
            return field.TextA.Data ? std::string_view(field.TextA.Data, static_cast<std::size_t>(field.TextLen)) : std::string_view();
        }

        ImGuiKey imguiKey(const EditKey key)
        {
            switch (key) {
            case EditKey::Backspace:
                return ImGuiKey_Backspace;
            case EditKey::Left:
                return ImGuiKey_LeftArrow;
            case EditKey::Right:
                return ImGuiKey_RightArrow;
            case EditKey::A:
                return ImGuiKey_A;
            case EditKey::Enter:
                return ImGuiKey_Enter;
            case EditKey::Ctrl:
                return ImGuiMod_Ctrl;
            }
            return ImGuiKey_None;
        }

        std::string_view actionName(const KeyAction action)
        {
            switch (action) {
            case KeyAction::Character:
                return "Character";
            case KeyAction::Space:
                return "Space";
            case KeyAction::Backspace:
                return "Backspace";
            case KeyAction::Clear:
                return "Clear";
            case KeyAction::Left:
                return "Left";
            case KeyAction::Right:
                return "Right";
            case KeyAction::Shift:
                return "Shift";
            case KeyAction::Caps:
                return "Caps";
            case KeyAction::ToPage:
                return "ToPage";
            case KeyAction::NewLine:
                return "Enter";
            case KeyAction::Done:
                return "Done";
            case KeyAction::Line:
                return "Line";
            }
            return "";
        }

        /**
         * The framework's text a key that does something says, by what it does: none for a key that types a character,
         * turns the page, whose label is a sample of it, or is drawn as a symbol.
         */
        std::string_view actionTextKey(const KeyAction action)
        {
            switch (action) {
            case KeyAction::Space:
                return "f4cf.keyboard.space";
            case KeyAction::Clear:
                return "f4cf.keyboard.clear";
            case KeyAction::Done:
                return "f4cf.keyboard.done";
            default:
                return {};
            }
        }

        /**
         * Draws the symbol of a key that has one, as keyboards print them in every language, centered on the key: an
         * arrow for Left and Right, an outlined arrow up for Shift and one on a bar for Caps, a tag with a cross for
         * Backspace, and an arrow down and to the left for Enter. They are drawn, as the font has none of them. `size`
         * is half the height of the symbol. Returns whether the key has one.
         */
        bool drawKeySymbol(ImDrawList* drawList, const KeyAction action, const ImVec2 center, const float size, const ImU32 color)
        {
            const float line = (std::max)(1.5f, size * 0.22f);
            const auto at = [&](const float x, const float y) {
                return ImVec2(center.x + x * size, center.y + y * size);
            };
            const auto arrowUp = [&](const float top, const float bottom) {
                const ImVec2 points[] = { at(0.0f, top),
                    at(0.95f, top + 0.95f),
                    at(0.45f, top + 0.95f),
                    at(0.45f, bottom),
                    at(-0.45f, bottom),
                    at(-0.45f, top + 0.95f),
                    at(-0.95f, top + 0.95f) };
                drawList->AddPolyline(points, static_cast<int>(std::size(points)), color, ImDrawFlags_Closed, line);
            };
            switch (action) {
            case KeyAction::Left:
            case KeyAction::Right: {
                const float pointing = action == KeyAction::Left ? -1.0f : 1.0f;
                drawList->AddTriangleFilled(at(pointing, 0.0f), at(-pointing, -1.0f), at(-pointing, 1.0f), color);
                return true;
            }
            case KeyAction::Shift:
                arrowUp(-1.0f, 1.0f);
                return true;
            case KeyAction::Caps:
                arrowUp(-1.15f, 0.45f);
                drawList->AddRectFilled(at(-0.45f, 0.75f), ImVec2(center.x + 0.45f * size, center.y + 0.75f * size + line * 1.5f), color);
                return true;
            case KeyAction::Backspace: {
                const ImVec2 points[] = { at(-1.4f, 0.0f), at(-0.65f, -0.85f), at(1.3f, -0.85f), at(1.3f, 0.85f), at(-0.65f, 0.85f) };
                drawList->AddPolyline(points, static_cast<int>(std::size(points)), color, ImDrawFlags_Closed, line);
                drawList->AddLine(at(0.0f, -0.4f), at(0.8f, 0.4f), color, line);
                drawList->AddLine(at(0.0f, 0.4f), at(0.8f, -0.4f), color, line);
                return true;
            }
            case KeyAction::NewLine: {
                const ImVec2 points[] = { at(1.1f, -1.0f), at(1.1f, 0.35f), at(-0.6f, 0.35f) };
                drawList->AddPolyline(points, static_cast<int>(std::size(points)), color, ImDrawFlags_None, line);
                drawList->AddTriangleFilled(at(-1.3f, 0.35f), at(-0.55f, -0.3f), at(-0.55f, 1.0f), color);
                return true;
            }
            default:
                return false;
            }
        }

        std::string_view pageName(const internal::KeyboardPage page)
        {
            switch (page) {
            case internal::KeyboardPage::Symbols:
                return "symbols";
            case internal::KeyboardPage::Accents:
                return "accents";
            case internal::KeyboardPage::Numeric:
                return "numeric";
            case internal::KeyboardPage::Letters:
                break;
            }
            return "letters";
        }

        /**
         * What the keys care for of the field ImGui edits: its lines, and the number it takes, as its code told it
         * (setItemNumberField), or as ImGui's number filters have it, any number.
         */
        internal::KeyboardField fieldKind(const ImGuiInputTextState& field)
        {
            internal::KeyboardField kind{ .multiline = (field.Flags & ImGuiInputTextFlags_Multiline) != 0,
                .ctrlEnterForNewLine = (field.Flags & ImGuiInputTextFlags_CtrlEnterForNewLine) != 0 };
            if (const auto number = internal::numberFieldOf(field.ID)) {
                kind.number = true;
                kind.decimals = number->decimals;
                kind.negatives = number->takesNegative();
            } else if ((field.Flags & (ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_CharsScientific)) != 0) {
                kind.number = true;
            }
            return kind;
        }

        ImU32 packed(const render::Color& color)
        {
            return ImGui::ColorConvertFloat4ToU32(ImVec4(color.r, color.g, color.b, color.a));
        }

        input::Hand handOf(const bool primaryHand)
        {
            return primaryHand ? input::Hand::Primary : input::Hand::Offhand;
        }

        /**
         * A canvas as a transform, and its size in the world: centered on its quad as it is when flat, with its
         * right as x, the way it faces away from its front as y, and its up as z, as a canvas's placement has them.
         */
        struct CanvasFrame
        {
            RE::NiTransform transform;
            float width = 0.0f;
            float height = 0.0f;
        };

        CanvasFrame canvasFrame(const PointerTarget& canvas)
        {
            const RE::NiPoint3 across = canvas.topRight - canvas.topLeft;
            const RE::NiPoint3 down = canvas.bottomLeft - canvas.topLeft;
            const RE::NiPoint3 right = MatrixUtils::vec3Norm(across);
            const RE::NiPoint3 downward = MatrixUtils::vec3Norm(down);
            const RE::NiPoint3 forward = MatrixUtils::vec3Cross(right, downward);
            const RE::NiPoint3 up = downward * -1.0f;

            CanvasFrame frame;
            // the rows of a rotation are its axes in the world, and getMatrix takes its values a column at a time
            frame.transform.rotate = MatrixUtils::getMatrix(right.x, forward.x, up.x, right.y, forward.y, up.y, right.z, forward.z, up.z);
            frame.transform.translate = canvas.topLeft + across * 0.5f + down * 0.5f;
            frame.transform.scale = 1.0f;
            frame.width = MatrixUtils::vec3Len(across);
            frame.height = MatrixUtils::vec3Len(down);
            return frame;
        }

        /**
         * Where the keyboard is put from the canvas of the field until the player moves it: its top over the canvas's
         * bottom edge, a little nearer the player than its plane, so it is in front where they overlap, centered,
         * the full keyboard as wide as the style's share of the canvas and the numeric one at its scale, with its top
         * tilted back so it faces up toward the player.
         */
        RE::NiTransform defaultOffset(const CanvasFrame& canvas, const KeyboardStyle& style, const float heightUnits)
        {
            const float height = canvas.width * style.widthShare * heightUnits / WIDTH_UNITS;
            const float tilt = style.tiltDegrees * std::numbers::pi_v<float> / 180.0f;
            const float sine = std::sin(tilt);
            const float cosine = std::cos(tilt);

            RE::NiTransform offset;
            // turned around its x by the tilt: its up leans away from the player, and so does the way it faces
            offset.rotate = MatrixUtils::getMatrix(1.0f, 0.0f, 0.0f, 0.0f, cosine, sine, 0.0f, -sine, cosine);
            // its top edge is the gap from the canvas's bottom, and its center half its height down its tilted up from
            // there, all of it nearer the player than the canvas, whose front faces against its y
            offset.translate =
                RE::NiPoint3(0.0f, -sine * height * 0.5f - canvas.width * DEFAULT_NEAR_SHARE, -canvas.height * 0.5f - canvas.width * DEFAULT_GAP_SHARE - cosine * height * 0.5f);
            offset.scale = 1.0f;
            return offset;
        }
    }

    Keyboard& Keyboard::get()
    {
        static Keyboard instance;
        return instance;
    }

    /**
     * How the keyboard looks, all of it at once: start from style() to change one part. The size and tilt apply
     * the next time it is shown.
     */
    void Keyboard::setStyle(const KeyboardStyle& style)
    {
        _style = style;
        for (const auto& panel : { _panel, _numericPanel }) {
            if (panel) {
                panel->setStyle({ .color = _style.text,
                    .background = _style.background,
                    .borderColor = _style.border,
                    .borderThicknessUnits = BORDER_UNITS,
                    .cornerRadiusUnits = CORNER_UNITS,
                    .padding = vrui::UIPadding::all(0.0f) });
            }
        }
    }

    /**
     * The binding that closes the keyboard and leaves the field with its text, as Done does: on the hand whose ray
     * is on the keyboard or on the canvas of the field. Disabled by default. A mod gives its Back binding, so Back
     * ends typing as it ends any other edit.
     */
    void Keyboard::setCloseBinding(const input::InputBinding& binding)
    {
        _closeBinding = binding;
    }

    /**
     * The keyboard, after the pointer and before each ImGui frame of the main context, which is current. It is
     * shown while ImGui edits a text field on one of the given interactive canvases, and hidden when the field is
     * left or no such canvas is shown. While it is shown, the hands on it press its keys, and what they type is
     * given to ImGui, one stroke a frame.
     * @param canvases the interactive canvases that are shown, the keyboard's own among them
     */
    void Keyboard::update(const std::span<const PointerTarget> canvases, const float deltaSeconds)
    {
        ImGuiInputTextState* field = canvases.empty() ? nullptr : editedField();
        const PointerTarget* canvas = field ? fieldCanvas(canvases) : nullptr;
        if (!canvas) {
            if (_open) {
                close();
            }
            // the keys that are down are let go of
            giveInput();
            return;
        }

        updateField(*field, *canvas);
        if (!_open) {
            return;
        }

        for (const bool primaryHand : { true, false }) {
            updateHand(primaryHand, *field, deltaSeconds);
        }
        checkCloseBinding();
        giveInput();
        readField(*field);
    }

    /**
     * What the keyboard shows: its page, Shift and Caps, the field's text and caret as its line has them, each hand on
     * it, and the keys of the page with their places. The keys are laid out as of the last frame that showed it.
     */
    Keyboard::Report Keyboard::report() const
    {
        const Layout parts = layout();
        Report report{ .open = _open,
            .page = std::string(pageName(_typing.page())),
            .shift = _typing.shift(),
            .caps = _typing.caps(),
            .text = _text,
            .cursor = _cursor,
            .width = parts.size.x,
            .height = parts.size.y };
        for (const bool primaryHand : { true, false }) {
            const auto& point = pointer().ownCanvasHand(primaryHand);
            const Hand& hand = _hands[primaryHand ? 0 : 1];
            report.hands[primaryHand ? 0 : 1] = { .on = point.on,
                .x = point.x,
                .y = point.y,
                .down = point.down,
                .key = hand.key ? std::string(_typing.labelOf(*hand.key)) : std::string() };
        }
        for (const auto& rect : _keys) {
            report.keys.push_back({ .label = std::string(_typing.labelOf(*rect.key)),
                .action = std::string(actionName(rect.key->action)),
                .x = parts.keysMin.x + rect.x,
                .y = parts.keysMin.y + rect.y,
                .width = rect.width,
                .height = rect.height,
                .enabled = _typing.isEnabled(*rect.key) });
        }
        return report;
    }

    /**
     * Press a key of the page that is shown, as a hand's pull on it does: by its label as it shows it, or by its
     * action (Backspace, Space, Done, ...). Refused, with why, while the keyboard is not shown, for a key the page does
     * not have, and for a key that does nothing in this field, which is dimmed.
     */
    std::expected<void, std::string> Keyboard::pressKey(const std::string_view name)
    {
        if (!_open) {
            return std::unexpected(std::string("the keyboard is not shown"));
        }
        const auto found = std::ranges::find_if(_keys, [&](const internal::KeyRect& rect) {
            return _typing.labelOf(*rect.key) == name || (rect.key->action != KeyAction::Character && actionName(rect.key->action) == name);
        });
        if (found == _keys.end()) {
            return std::unexpected(std::format("the keyboard's page has no key '{}'", name));
        }
        if (!_typing.isEnabled(*found->key)) {
            return std::unexpected(std::format("the key '{}' is dimmed: it does nothing in this field", name));
        }
        for (auto& stroke : _typing.press(*found->key)) {
            _queue.push(std::move(stroke));
        }
        refreshKeys();
        return {};
    }

    /**
     * Where the keys are on the keyboard's canvas, the full one's or the numeric one's, the line of the field's text
     * along their top: inside a margin, with the gap between keys the full keyboard's on both.
     */
    Keyboard::Layout Keyboard::layout() const
    {
        const bool numeric = _typing.page() == internal::KeyboardPage::Numeric;
        const ImVec2 size((numeric ? NUMERIC_WIDTH_UNITS : WIDTH_UNITS) * CANVAS_PIXELS_PER_UNIT, (numeric ? NUMERIC_HEIGHT_UNITS : HEIGHT_UNITS) * CANVAS_PIXELS_PER_UNIT);
        const float fullWidth = WIDTH_UNITS * CANVAS_PIXELS_PER_UNIT;
        const float margin = fullWidth * MARGIN_SHARE;
        return { .size = size, .keysMin = ImVec2(margin, margin), .keysMax = ImVec2(size.x - margin, size.y - margin), .gap = fullWidth * GAP_SHARE };
    }

    /**
     * Lay the keys of the page that is shown out again, when the page changed since they were.
     */
    void Keyboard::refreshKeys()
    {
        if (_layoutPage == _typing.page() && !_keys.empty()) {
            return;
        }
        const Layout parts = layout();
        _layoutPage = _typing.page();
        _keys = internal::layoutKeys(_layoutPage, parts.keysMax.x - parts.keysMin.x, parts.keysMax.y - parts.keysMin.y, parts.gap);
    }

    /**
     * The canvas of the field ImGui edits: the one whose window holds the field, or the first interactive canvas
     * when a popup holds it. Null for none.
     */
    const PointerTarget* Keyboard::fieldCanvas(const std::span<const PointerTarget> canvases) const
    {
        const ImGuiContext* context = ImGui::GetCurrentContext();
        const ImGuiWindow* window = context && context->ActiveIdWindow ? context->ActiveIdWindow->RootWindow : nullptr;
        const PointerTarget* first = nullptr;
        for (const auto& canvas : canvases) {
            if (canvas.ownContext) {
                continue;
            }
            if (window && canvas.canvas->name() == window->Name) {
                return &canvas;
            }
            if (!first) {
                first = &canvas;
            }
        }
        return first;
    }

    /**
     * Keep the keyboard on the field ImGui edits: shown for it, with the field's kind. Another field shows its first
     * page, with Shift and Caps off, and one of the other kind, a number's or a text's, the other panel in its place.
     */
    void Keyboard::updateField(const ImGuiInputTextState& field, const PointerTarget& canvas)
    {
        const internal::KeyboardField kind = fieldKind(field);
        const bool another = field.ID != _fieldId;
        _fieldId = field.ID;
        _typing.setField(kind);
        if (_open && kind.number != _numericShown) {
            close();
        }
        if (!_open) {
            open(canvas);
            return;
        }
        if (another) {
            _typing.reset();
        }
        follow(canvas);
    }

    /**
     * Show the keyboard for a field on the canvas: the numeric panel for a field that takes a number, else the full one
     * on the letters, with Shift and Caps off. A panel is made the first time it is shown, as a panel in the world. It
     * is put at its place from the canvas, and is drawn there from the next frame, when vrui has placed it.
     */
    void Keyboard::open(const PointerTarget& canvas)
    {
        _numericShown = _typing.field().number;
        auto& panel = _numericShown ? _numericPanel : _panel;
        if (!panel) {
            panel = _numericShown ? std::make_shared<UIImGuiPanel>("F4CF_NumericKeyboard", NUMERIC_WIDTH_UNITS, NUMERIC_HEIGHT_UNITS)
                                  : std::make_shared<UIImGuiPanel>("F4CF_Keyboard", WIDTH_UNITS, HEIGHT_UNITS);
            panel->setOwnContext(true);
            panel->setInteractive(true);
            panel->setContent([this] {
                draw();
            });
            setStyle(_style);
            vrui::uiManager().attachPresetToWorldAtHMD(panel, 0.0f);
        }

        _typing.reset();
        _queue.clear();
        _hands = {};
        _textScroll = 0.0f;

        const CanvasFrame frame = canvasFrame(canvas);
        _offset = _movedOffset.value_or(defaultOffset(frame, _style, _numericShown ? NUMERIC_HEIGHT_UNITS : HEIGHT_UNITS));
        // both panels at one scale, so their keys are one size
        const float scale = frame.width * _style.widthShare / WIDTH_UNITS;
        panel->setScale(scale);
        // bent as the canvas is: it is about as far from the player, so the two read as one surface
        panel->setCurveRadius(canvas.curveRadius > 0.0f ? canvas.curveRadius / scale : 0.0f);
        vrui::uiManager().setWorldPlace(panel, MatrixUtils::localToWorldTransform(frame.transform, _offset));
        panel->setVisibility(true);
        _open = true;
        logger::debug("The {} is shown for a text field on '{}'", _numericShown ? "numeric keyboard" : "keyboard", canvas.canvas->name());
    }

    /**
     * Hide the keyboard. The strokes it did not give yet are dropped, and the keys that are down are let go of.
     */
    void Keyboard::close()
    {
        shownPanel()->setVisibility(false);
        _open = false;
        _queue.clear();
        _hands = {};
        logger::debug("The keyboard is hidden");
    }

    /**
     * Keep the keyboard at its place from the canvas of the field, so it moves with the canvas. While a hand holds
     * it and moves it, the place it is moved to is the place from the canvas from then on, for the session.
     */
    void Keyboard::follow(const PointerTarget& canvas)
    {
        const auto& panel = shownPanel();
        const auto place = vrui::uiManager().getWorldPlace(panel);
        if (!place) {
            return;
        }
        const CanvasFrame frame = canvasFrame(canvas);
        if (place->held) {
            _offset = MatrixUtils::worldToLocalTransform(frame.transform, place->world);
            _movedOffset = _offset;
        } else {
            vrui::uiManager().setWorldPlace(panel, MatrixUtils::localToWorldTransform(frame.transform, _offset));
        }
    }

    /**
     * A hand on the keyboard: the key its ray is on, and what its trigger does. A pull on a key presses it, and the
     * key is held until the trigger is released, wherever the ray goes; Backspace and the caret keys repeat while
     * held. A pull on the line of the field's text puts the field's caret there. Each key pressed is a tick on the
     * hand; a key that does nothing now, as Enter on a one-line field, is not pressed.
     */
    void Keyboard::updateHand(const bool primaryHand, ImGuiInputTextState& field, const float deltaSeconds)
    {
        Hand& hand = _hands[primaryHand ? 0 : 1];
        const auto& point = pointer().ownCanvasHand(primaryHand);
        const Layout parts = layout();
        refreshKeys();
        const auto* rect = point.on ? internal::keyAt(_keys, point.x - parts.keysMin.x, point.y - parts.keysMin.y, parts.gap) : nullptr;
        hand.hovered = rect ? rect->key : nullptr;

        const bool down = point.on && point.down;
        const bool pressedNow = down && !hand.down;
        hand.down = down;
        if (pressedNow) {
            if (rect && rect->key->action == KeyAction::Line) {
                placeCaret(field, *rect, point.x - parts.keysMin.x);
                hand.key = nullptr;
            } else {
                hand.key = hand.hovered && _typing.isEnabled(*hand.hovered) ? hand.hovered : nullptr;
            }
        } else if (!down) {
            hand.key = nullptr;
        }

        int fired = 0;
        if (hand.key && hand.key->repeats()) {
            fired = hand.repeat.update(true, deltaSeconds);
        } else {
            hand.repeat.update(false, deltaSeconds);
            fired = hand.key && pressedNow ? 1 : 0;
        }
        for (int i = 0; i < fired; ++i) {
            for (auto& stroke : _typing.press(*hand.key)) {
                _queue.push(std::move(stroke));
            }
            input::haptics().trigger(handOf(primaryHand), input::HapticPattern::Tick);
        }
    }

    /**
     * Put the field's caret at the place of its text nearest to x, in the pixels of the keys' area, as the text was
     * drawn on the line in the last frame.
     */
    void Keyboard::placeCaret(ImGuiInputTextState& field, const internal::KeyRect& line, const float x)
    {
        if (_boundaries.empty() || _boundaries.size() != _boundaryX.size()) {
            return;
        }
        const float padding = line.height * 0.25f;
        const float fromTextStart = x - (line.x + padding) + _textScroll;
        const auto place = static_cast<int>((std::min)(_boundaries[internal::nearestBoundary(_boundaryX, fromTextStart)], static_cast<std::size_t>(field.TextLen)));
        field.SetSelection(place, place);
        field.CursorAnimReset();
    }

    /**
     * The close binding, on a hand whose ray is on the keyboard or on the canvas of the field: what Done gives, which
     * leaves the field with its text.
     */
    void Keyboard::checkCloseBinding()
    {
        if (!_closeBinding.isEnabled()) {
            return;
        }
        const PointerState& state = pointer().state();
        for (const bool primaryHand : { true, false }) {
            const bool points = pointer().ownCanvasHand(primaryHand).on || (state.canvas && state.primaryHand == primaryHand);
            if (points && input::controllers().check(_closeBinding, handOf(primaryHand))) {
                for (auto& stroke : _typing.done()) {
                    _queue.push(std::move(stroke));
                }
                input::haptics().trigger(handOf(primaryHand), input::HapticPattern::Tick);
                return;
            }
        }
    }

    /**
     * Give ImGui this frame's stroke: characters, keys pressed, or keys let go of.
     */
    void Keyboard::giveInput()
    {
        const auto input = _queue.next();
        if (input.empty() || !ImGui::GetCurrentContext()) {
            return;
        }
        auto& io = ImGui::GetIO();
        if (!input.text.empty()) {
            io.AddInputCharactersUTF8(input.text.c_str());
        }
        for (const EditKey key : input.pressed) {
            io.AddKeyEvent(imguiKey(key), true);
        }
        for (const EditKey key : input.released) {
            io.AddKeyEvent(imguiKey(key), false);
        }
    }

    /**
     * Keep the field's text, caret and selection, which the keyboard's line shows: the keyboard is drawn in its own
     * context, where the field is not.
     */
    void Keyboard::readField(const ImGuiInputTextState& field)
    {
        _text.assign(fieldText(field));
        _cursor = field.GetCursorPos();
        _selectionStart = field.GetSelectionStart();
        _selectionEnd = field.GetSelectionEnd();
    }

    /**
     * The keyboard's content, in its own context: the line of the field's text and the keys, drawn in the canvas's
     * pixels, which are the display's, as the canvas is its context's display.
     */
    void Keyboard::draw()
    {
        const Layout parts = layout();
        // a key that changed the page in this frame shows the new page
        refreshKeys();
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        drawList->PushClipRect(ImVec2(0.0f, 0.0f), parts.size, false);
        const auto line = std::ranges::find_if(_keys, [](const internal::KeyRect& rect) {
            return rect.key->action == KeyAction::Line;
        });
        if (line != _keys.end()) {
            const ImVec2 fieldMin(parts.keysMin.x + line->x, parts.keysMin.y + line->y);
            drawField(drawList, fieldMin, ImVec2(fieldMin.x + line->width, fieldMin.y + line->height));
        }
        drawKeys(drawList, parts);
        drawList->PopClipRect();
    }

    /**
     * The line of the field's text: the text, scrolled so the caret is in view, its selection and its caret. The
     * places a caret can be are kept, for a press on the line to put the caret at.
     */
    void Keyboard::drawField(ImDrawList* drawList, const ImVec2 fieldMin, const ImVec2 fieldMax)
    {
        const float height = fieldMax.y - fieldMin.y;
        drawList->AddRectFilled(fieldMin, fieldMax, packed(_style.field), height * KEY_ROUNDING_SHARE);

        ImFont* font = canvasFont(FontStyle::Regular);
        if (!font) {
            return;
        }
        const float fontSize = std::round(height * 0.55f);
        const float padding = height * 0.25f;
        const float viewWidth = fieldMax.x - fieldMin.x - padding * 2.0f;
        const char* text = _text.c_str();

        _boundaries = internal::utf8Boundaries(_text);
        _boundaryX.clear();
        for (const std::size_t boundary : _boundaries) {
            _boundaryX.push_back(font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text, text + boundary).x);
        }
        const auto xOf = [&](const int place) {
            const auto found = std::ranges::lower_bound(_boundaries, static_cast<std::size_t>((std::max)(place, 0)));
            return found == _boundaries.end() ? _boundaryX.back() : _boundaryX[found - _boundaries.begin()];
        };
        const float caretX = xOf(_cursor);
        _textScroll = internal::scrollToShow(_textScroll, caretX, viewWidth, _boundaryX.back());

        const float textX = fieldMin.x + padding - _textScroll;
        const float textY = fieldMin.y + (height - fontSize) * 0.5f;
        drawList->PushClipRect(ImVec2(fieldMin.x + padding, fieldMin.y), ImVec2(fieldMax.x - padding, fieldMax.y), true);
        if (_selectionStart != _selectionEnd) {
            const float from = xOf((std::min)(_selectionStart, _selectionEnd));
            const float to = xOf((std::max)(_selectionStart, _selectionEnd));
            drawList->AddRectFilled(ImVec2(textX + from, textY), ImVec2(textX + to, textY + fontSize), packed(_style.selection));
        }
        drawList->AddText(font, fontSize, ImVec2(textX, textY), packed(_style.text), text, text + _text.size());
        // the caret blinks as a field's does
        if (std::fmod(ImGui::GetTime(), 1.0) < 0.6) {
            const float caretWidth = (std::max)(2.0f, fontSize * 0.08f);
            drawList->AddRectFilled(ImVec2(textX + caretX, textY), ImVec2(textX + caretX + caretWidth, textY + fontSize), packed(_style.accent));
        }
        drawList->PopClipRect();
    }

    /**
     * The keys of the page: a key held down, and Shift or Caps while on, in the accent color, the keys that do not
     * type a character darker, and a key a ray is on lighter. A key that does nothing now is dimmed whole, its fill and
     * its label at the style's disabled opacity, as a disabled row is, and has no hover. Left, Right, Shift, Caps, Backspace and Enter are symbols, and the other keys that do something words in
     * the mod's language. The line is drawn as the field's.
     */
    void Keyboard::drawKeys(ImDrawList* drawList, const Layout& parts)
    {
        ImFont* font = canvasFont(FontStyle::Regular);
        for (const auto& rect : _keys) {
            const KeyboardKey& key = *rect.key;
            if (key.action == KeyAction::Line) {
                continue;
            }
            const bool enabled = _typing.isEnabled(key);
            const bool held = std::ranges::any_of(_hands, [&](const Hand& hand) {
                return hand.key == &key;
            });
            const bool hovered = enabled && std::ranges::any_of(_hands, [&](const Hand& hand) {
                return hand.hovered == &key;
            });
            const bool accented = held || _typing.isOn(key);
            const bool function = key.action != KeyAction::Character && key.action != KeyAction::Space;

            const ImVec2 keyMin(parts.keysMin.x + rect.x, parts.keysMin.y + rect.y);
            const ImVec2 keyMax(keyMin.x + rect.width, keyMin.y + rect.height);
            const render::Color* fill = &_style.accent;
            if (!accented) {
                fill = function ? (hovered ? &_style.functionKeyHovered : &_style.functionKey) : (hovered ? &_style.keyHovered : &_style.key);
            }
            render::Color fillColor = *fill;
            render::Color labelColor = accented ? _style.accentText : _style.text;
            if (!enabled) {
                fillColor.a *= _style.disabledOpacity;
                labelColor.a *= _style.disabledOpacity;
            }
            drawList->AddRectFilled(keyMin, keyMax, packed(fillColor), rect.height * KEY_ROUNDING_SHARE);
            const ImU32 textColor = packed(labelColor);

            const ImVec2 center((keyMin.x + keyMax.x) * 0.5f, (keyMin.y + keyMax.y) * 0.5f);
            if (drawKeySymbol(drawList, key.action, center, rect.height * 0.18f, textColor)) {
                continue;
            }
            if (!font) {
                continue;
            }
            // a word in the player's language, which a key too narrow for it shows in a smaller size
            const auto textKey = actionTextKey(key.action);
            const std::string label = textKey.empty() ? std::string(_typing.labelOf(key)) : common::text(textKey);
            const bool word = key.action != KeyAction::Character;
            float fontSize = std::round(rect.height * (word ? WORD_TEXT_SHARE : KEY_TEXT_SHARE));
            ImVec2 extent = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, label.data(), label.data() + label.size());
            if (const float room = (keyMax.x - keyMin.x) * 0.9f; extent.x > room) {
                fontSize = std::floor(fontSize * room / extent.x);
                extent = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, label.data(), label.data() + label.size());
            }
            drawList->AddText(font, fontSize, ImVec2(center.x - extent.x * 0.5f, center.y - extent.y * 0.5f), textColor, label.data(), label.data() + label.size());
        }
    }
}
