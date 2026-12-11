#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "core/common/CommonUtils.h"
#include "core/imgui/ImGuiFonts.h"
#include "core/imgui/controls/Controls.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "core/imgui/controls/Text.h"
#include "core/input/HapticPatterns.h"

using namespace f4cf;
using namespace f4cf::imgui::controls;

namespace
{
    constexpr ImVec2 AWAY(-100.0f, -100.0f);

    /**
     * An ImGui context with the canvas font and no renderer, whose frames draw labelled rows in a window over the
     * display, with the controls' frame around them, and record their targets.
     */
    struct TestContext
    {
        TestContext()
        {
            ImGui::CreateContext();
            auto& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.ConfigInputTrickleEventQueue = false;
            io.DisplaySize = ImVec2(900.0f, 600.0f);
            io.DeltaTime = 1.0f / 90.0f;
            io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
            imgui::internal::loadCanvasFont(get().theme().bodyFontSize);
            get().applyImGuiStyle();
            get().text() = {};
            targets().setRecording(true);
        }

        TestContext(const TestContext&) = delete;
        TestContext& operator=(const TestContext&) = delete;

        ~TestContext()
        {
            targets().setRecording(false);
            get().text() = {};
            ImGui::DestroyContext();
        }

        /**
         * A frame of the rows, with the mouse at a point and its button down or up. Keeps whether the last row was
         * ImGui's last item under the ray, and whether a press asked for its pulse.
         */
        void frame(const std::function<void()>& rows, const ImVec2& mouse = AWAY, const bool down = false)
        {
            auto& io = ImGui::GetIO();
            io.AddMousePosEvent(mouse.x, mouse.y);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
            ImGui::NewFrame();
            get().beginFrame(io.DeltaTime);
            ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
            ImGui::SetNextWindowSize(io.DisplaySize);
            ImGui::Begin("Test", nullptr, ImGuiWindowFlags_NoDecoration);
            rows();
            itemHovered = ImGui::IsItemHovered();
            ImGui::End();
            get().endFrame();
            pulsed = get().pulsed();
            ImGui::EndFrame();
        }

        /**
         * A pull and a release of the trigger at a point.
         */
        void press(const std::function<void()>& rows, const ImVec2& at)
        {
            frame(rows, at);
            frame(rows, at, true);
            frame(rows, at);
        }

        bool itemHovered = false;
        bool pulsed = false;
    };

    /**
     * The row of a label in the last frame.
     */
    ImRect rowOf(const std::string_view label)
    {
        for (const auto& kept : targets().targets()) {
            if (kept.kind == target::ROW && kept.key == label) {
                return kept.rect;
            }
        }
        return {};
    }

    /**
     * Where the trigger is pulled on a row: at its left, on its label, away from its control.
     */
    ImVec2 onLabel(const std::string_view label)
    {
        const auto row = rowOf(label);
        return { row.Min.x + 40.0f, row.GetCenter().y };
    }
}

TEST_CASE("Controls labelled: a switcher's press turns it once, with its pulse, and the row is the last item and a target")
{
    TestContext context;
    bool on = false;
    int changes = 0;
    const auto rows = [&] {
        changes += labelledSwitcher("Enabled", on) ? 1 : 0;
    };
    context.frame(rows);
    REQUIRE(rowOf("Enabled").GetWidth() > CONTROL_COLUMN_WIDTH);
    const auto at = onLabel("Enabled");

    context.frame(rows, at);
    context.frame(rows, at);
    CHECK(context.itemHovered);
    context.frame(rows, at, true);
    CHECK_FALSE(on);
    context.frame(rows, at);
    CHECK(on);
    CHECK(changes == 1);
    CHECK(context.pulsed);
    context.frame(rows, at);
    CHECK(changes == 1);
    CHECK_FALSE(context.pulsed);
}

TEST_CASE("Controls labelled: a disabled row changes nothing and asks for no pulse")
{
    TestContext context;
    bool on = false;
    float value = 2.0f;
    std::size_t chosen = 0;
    constexpr std::array<std::string_view, 3> OPTIONS{ "A", "B", "C" };
    const Labelled disabled{ .disabled = true };
    bool changed = false;
    const auto rows = [&] {
        changed = labelledSwitcher("Switcher", on, disabled) || changed;
        changed = labelledSlider("Slider", value, { .min = 0.0f, .max = 10.0f, .step = 1.0f }, {}, disabled) || changed;
        changed = labelledStepper("Stepper", chosen, OPTIONS, disabled) || changed;
        changed = labelledButton("Button", "Run", disabled) || changed;
    };
    context.frame(rows);
    for (const auto* label : { "Switcher", "Slider", "Stepper", "Button" }) {
        context.press(rows, onLabel(label));
        CHECK_FALSE(context.pulsed);
    }
    CHECK_FALSE(changed);
    CHECK_FALSE(on);
    CHECK(common::fEqual(value, 2.0f));
    CHECK(chosen == 0);
}

TEST_CASE("Controls labelled: a slider's drag writes as it is let go, on a step of the range")
{
    TestContext context;
    float value = 0.0f;
    int writes = 0;
    const auto rows = [&] {
        writes += labelledSlider("Distance", value, { .min = 0.0f, .max = 10.0f, .step = 1.0f }, { .decimals = 1, .unit = " m" }) ? 1 : 0;
    };
    context.frame(rows);
    const auto row = rowOf("Distance");
    // the track is in the column at the right of the row, between its arrows, before the value's box
    const float trackLeft = row.Max.x - CONTROL_COLUMN_WIDTH + 40.0f;
    const float trackRight = row.Max.x - 104.0f - get().theme().space2 - 40.0f;
    const float y = row.GetCenter().y;

    context.frame(rows, ImVec2(trackLeft, y));
    context.frame(rows, ImVec2(trackLeft, y), true);
    CHECK(context.pulsed);
    context.frame(rows, ImVec2(trackRight, y), true);
    CHECK(writes == 0);
    CHECK(common::fEqual(value, 0.0f));
    context.frame(rows, ImVec2(trackRight, y));
    CHECK(writes == 1);
    CHECK(value > 5.0f);
    CHECK(common::fEqual(value, std::round(value)));
}

TEST_CASE("Controls labelled: a slider's format writes its text from the value shown, which follows a drag")
{
    TestContext context;
    float value = 0.0f;
    std::vector<float> formatted;
    const SliderText text{ .format = [&](const float shown) {
        formatted.push_back(shown);
        return std::format("{:02.0f}:00", shown);
    } };
    const auto rows = [&] {
        labelledSlider("Hour", value, { .min = 0.0f, .max = 23.0f, .step = 1.0f }, text);
    };
    context.frame(rows);
    REQUIRE_FALSE(formatted.empty());
    CHECK(common::fEqual(formatted.back(), 0.0f));
    const auto row = rowOf("Hour");
    const float trackLeft = row.Max.x - CONTROL_COLUMN_WIDTH + 40.0f;
    const float trackRight = row.Max.x - 104.0f - get().theme().space2 - 40.0f;
    const float y = row.GetCenter().y;

    context.frame(rows, ImVec2(trackLeft, y));
    context.frame(rows, ImVec2(trackLeft, y), true);
    context.frame(rows, ImVec2(trackRight, y), true);
    CHECK(common::fEqual(value, 0.0f));
    CHECK(formatted.back() > 10.0f);
}

TEST_CASE("Controls labelled: a stepper's press on its row goes to the next option, and from the last to the first")
{
    TestContext context;
    std::size_t chosen = 1;
    constexpr std::array<std::string_view, 2> OPTIONS{ "Low", "High" };
    int changes = 0;
    const auto rows = [&] {
        changes += labelledStepper("Quality", chosen, OPTIONS) ? 1 : 0;
    };
    context.frame(rows);
    context.press(rows, onLabel("Quality"));
    CHECK(chosen == 0);
    CHECK(changes == 1);
    CHECK(context.pulsed);
}

TEST_CASE("Controls labelled: a dropdown's press opens its list, and a press on another option picks it")
{
    TestContext context;
    std::size_t chosen = 0;
    constexpr std::array<std::string_view, 3> OPTIONS{ "Red", "Green", "Blue" };
    int changes = 0;
    const auto rows = [&] {
        changes += labelledDropdown("Color", chosen, OPTIONS) ? 1 : 0;
    };
    context.frame(rows);
    context.press(rows, onLabel("Color"));
    CHECK(context.pulsed);
    CHECK(get().isListOpen());

    context.frame(rows);
    ImRect blue;
    for (const auto& kept : targets().targets()) {
        if (kept.kind == target::OPTION && kept.key == "Blue") {
            blue = kept.rect;
        }
    }
    REQUIRE(blue.GetWidth() > 0.0f);
    context.press(rows, blue.GetCenter());
    CHECK(chosen == 2);
    CHECK(changes == 1);
}

TEST_CASE("Controls labelled: a text's press starts its edit, and the text is written once as Enter ends it")
{
    TestContext context;
    std::string text = "old";
    int changes = 0;
    const auto rows = [&] {
        changes += labelledText("Name", text) ? 1 : 0;
    };
    context.frame(rows);
    context.press(rows, onLabel("Name"));
    CHECK(context.pulsed);
    context.frame(rows);
    ImGui::GetIO().AddInputCharactersUTF8(" and new");
    context.frame(rows);
    CHECK(changes == 0);
    for (const bool down : { true, false }) {
        ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, down);
        context.frame(rows);
    }
    CHECK(text == "old and new");
    CHECK(changes == 1);
}

TEST_CASE("Controls labelled: a press on a slider's value types one, rounded to its decimals, and none with a format")
{
    const auto typed = [](const SliderText& text) {
        TestContext context;
        float value = 2.0f;
        const auto rows = [&] {
            labelledSlider("Distance", value, { .min = 0.0f, .max = 10.0f, .step = 0.5f }, text);
        };
        context.frame(rows);
        const auto row = rowOf("Distance");
        const ImVec2 valueBox(row.Max.x - 50.0f, row.GetCenter().y);
        context.press(rows, valueBox);
        context.frame(rows, valueBox);
        ImGui::GetIO().AddInputCharactersUTF8("3.14");
        context.frame(rows, valueBox);
        for (const bool down : { true, false }) {
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, down);
            context.frame(rows, valueBox);
        }
        return value;
    };
    CHECK(common::fEqual(typed({ .decimals = 1, .unit = " m" }), 3.1f));
    CHECK(common::fEqual(typed({ .format =
                                     [](const float value) {
                                         return std::format("{}", value);
                                     } }),
        2.0f));
}

TEST_CASE("Controls labelled: a button's press on its row returns true once, and a value is a row with no press")
{
    TestContext context;
    int presses = 0;
    const auto rows = [&] {
        presses += labelledButton("Reload", "Run", {}, Icon::Refresh) ? 1 : 0;
        labelledValue("Version", "1.2.3");
    };
    context.frame(rows);
    context.press(rows, onLabel("Reload"));
    CHECK(presses == 1);
    CHECK(context.pulsed);
    context.press(rows, onLabel("Version"));
    CHECK_FALSE(context.pulsed);
    CHECK(rowOf("Version").GetWidth() > 0.0f);
}

TEST_CASE("Controls labelled: the press pulse is the lightest pattern until a mod sets another or none")
{
    REQUIRE(get().pressPulse() == input::HapticPattern::Tick);
    get().setPressPulse(std::nullopt);
    CHECK_FALSE(get().pressPulse().has_value());
    get().setPressPulse(input::HapticPattern::Tick);
}

TEST_CASE("Controls labelled: a press in a row's slot is not the row's, one beside it is, and its target is by its key")
{
    TestContext context;
    bool on = false;
    constexpr float SLOT = 60.0f;
    const auto rows = [&] {
        labelledSwitcher("Enabled", on, { .dot = true, .slot = SLOT, .key = "setting.enabled" }, "Aus", "An");
    };
    context.frame(rows);
    // the row's target is by its key
    CHECK(rowOf("Enabled").GetWidth() < 1.0f);
    const auto row = rowOf("setting.enabled");
    REQUIRE(row.GetWidth() > CONTROL_COLUMN_WIDTH);

    context.press(rows, ImVec2(row.Max.x - SLOT * 0.5f, row.GetCenter().y));
    CHECK_FALSE(on);
    CHECK_FALSE(context.pulsed);

    context.press(rows, onLabel("setting.enabled"));
    CHECK(on);
}

TEST_CASE("Controls labelled: a tag follows the label, which is cut before it so the tag shows before the control")
{
    TestContext context;
    const std::string longLabel(200, 'W');
    std::string_view label = "Boston Airport";
    std::string_view tag = "Not discovered";
    // the outline's vertices of the last row, in the frame border's color: the tag's alone, as a value has no frame
    std::vector<float> outlineXs;
    const auto rows = [&] {
        auto* drawList = ImGui::GetWindowDrawList();
        const int first = drawList->VtxBuffer.Size;
        labelledValue(label, "12", { .tag = tag });
        outlineXs.clear();
        for (int i = first; i < drawList->VtxBuffer.Size; ++i) {
            if (drawList->VtxBuffer[i].col == ImGui::GetColorU32(get().colors().frameBorder)) {
                outlineXs.push_back(drawList->VtxBuffer[i].pos.x);
            }
        }
    };
    const auto& theme = get().theme();
    // the left of the value's box, at the row's right
    const auto valueLeft = [&] {
        return rowOf(label).Max.x - (std::min)(textWidth("12") + theme.space3, CONTROL_COLUMN_WIDTH);
    };

    context.frame(rows);
    REQUIRE_FALSE(outlineXs.empty());
    const auto row = rowOf(label);
    const float labelEnd = row.Min.x + headingTextInset() + textWidth(label);
    CHECK((std::ranges::min)(outlineXs) >= labelEnd);
    CHECK((std::ranges::max)(outlineXs) <= valueLeft());

    // a label too long for the row is cut, and the tag still ends before the value
    label = longLabel;
    context.frame(rows);
    REQUIRE_FALSE(outlineXs.empty());
    CHECK((std::ranges::max)(outlineXs) <= valueLeft());

    // no tag, no outline
    tag = {};
    context.frame(rows);
    CHECK(outlineXs.empty());
}

namespace
{
    /**
     * The middle of an action row's button: in the value's place at the row's right.
     */
    ImVec2 onActionButton(const std::string_view label)
    {
        const auto row = rowOf(label);
        constexpr SliderLayout LAYOUT;
        return { row.Max.x - LAYOUT.valueWidth * 0.5f, row.GetCenter().y };
    }

    std::string addText(const int amount)
    {
        return std::format("Add {}", amount);
    }
}

TEST_CASE("Controls labelled: an action's button runs it with the slider's amount, and a plain one is pressed anywhere on its row")
{
    TestContext context;
    constexpr std::array STOPS{ 1, 10, 100 };
    std::size_t stop = 1;
    std::size_t plainStop = 0;
    std::vector<int> ran;
    const auto rows = [&] {
        if (const auto pressed = labelledAction("Add", stop, { .stops = STOPS, .buttonText = addText }).amount) {
            ran.push_back(*pressed);
        }
        if (const auto pressed = labelledAction("Refill", plainStop, { .buttonText = [](int) {
                return std::string("Refill");
            } }).amount) {
            ran.push_back(-*pressed);
        }
    };
    context.frame(rows);

    context.press(rows, onActionButton("Add"));
    CHECK(context.pulsed);
    // a press on the label of a row with a slider runs nothing
    context.press(rows, onLabel("Add"));
    context.press(rows, onLabel("Refill"));

    CHECK(ran == std::vector<int>{ 10, -1 });
}

TEST_CASE("Controls labelled: a second button before a plain action's takes its own press, and the row's press elsewhere is the main button's")
{
    TestContext context;
    std::size_t stop = 0;
    int goes = 0;
    int discovers = 0;
    bool onSecond = false;
    const auto rows = [&] {
        const auto pressed = labelledAction("Concord",
            stop,
            { .buttonText =
                    [](int) {
                        return std::string("Go");
                    },
                .secondText = "Discover" },
            { .key = "marker" });
        goes += pressed.amount ? 1 : 0;
        discovers += pressed.second ? 1 : 0;
        onSecond = pressed.onSecond;
    };
    context.frame(rows);
    std::optional<ImRect> second;
    for (const auto& kept : targets().targets()) {
        if (kept.kind == target::BUTTON && kept.key == "marker/Discover") {
            second = kept.rect;
        }
    }
    REQUIRE(second);
    // the second button stands before the main one, in the value's place
    constexpr SliderLayout LAYOUT;
    CHECK(second->Max.x < rowOf("marker").Max.x - LAYOUT.valueWidth);

    context.press(rows, second->GetCenter());
    CHECK(discovers == 1);
    CHECK(goes == 0);
    CHECK(context.pulsed);
    context.frame(rows, second->GetCenter());
    CHECK(onSecond);

    context.press(rows, onLabel("marker"));
    context.press(rows, onActionButton("marker"));
    CHECK(goes == 2);
    CHECK(discovers == 1);
}

TEST_CASE("Controls labelled: a disabled action's row runs nothing, but its second button kept enabled takes its press")
{
    TestContext context;
    std::size_t stop = 0;
    int goes = 0;
    int removes = 0;
    int keptRemoves = 0;
    bool onSecond = false;
    const auto goText = [](int) {
        return std::string("Go");
    };
    const auto rows = [&] {
        const auto plain = labelledAction("Plain", stop, { .buttonText = goText, .secondText = "Remove" }, { .disabled = true });
        goes += plain.amount ? 1 : 0;
        removes += plain.second ? 1 : 0;
        const auto kept = labelledAction("Kept", stop, { .buttonText = goText, .secondText = "Remove", .secondWhileDisabled = true }, { .disabled = true });
        goes += kept.amount ? 1 : 0;
        keptRemoves += kept.second ? 1 : 0;
        onSecond = kept.onSecond;
    };
    context.frame(rows);
    const auto secondOf = [](const std::string& key) {
        for (const auto& kept : targets().targets()) {
            if (kept.kind == target::BUTTON && kept.key == key + "/Remove") {
                return std::optional(kept.rect);
            }
        }
        return std::optional<ImRect>();
    };
    const auto plainSecond = secondOf("Plain");
    const auto keptSecond = secondOf("Kept");
    REQUIRE(plainSecond);
    REQUIRE(keptSecond);

    context.press(rows, plainSecond->GetCenter());
    CHECK(removes == 0);
    CHECK_FALSE(context.pulsed);

    context.press(rows, onLabel("Kept"));
    context.press(rows, onActionButton("Kept"));
    CHECK(goes == 0);
    CHECK(keptRemoves == 0);
    CHECK_FALSE(context.pulsed);

    context.press(rows, keptSecond->GetCenter());
    CHECK(keptRemoves == 1);
    CHECK(context.pulsed);
    context.frame(rows, keptSecond->GetCenter());
    CHECK(onSecond);
}

TEST_CASE("Controls labelled: an action's main button disabled alone runs nothing, on it or on the row, while its second button takes its press")
{
    TestContext context;
    std::size_t stop = 0;
    int attaches = 0;
    int addsLoose = 0;
    const auto attachText = [](int) {
        return std::string("Attach");
    };
    const auto rows = [&] {
        const auto attached = labelledAction("Attached", stop, { .buttonText = attachText, .secondText = "Add loose", .mainDisabled = true });
        attaches += attached.amount ? 1 : 0;
        addsLoose += attached.second ? 1 : 0;
    };
    context.frame(rows);
    std::optional<ImRect> second;
    for (const auto& kept : targets().targets()) {
        if (kept.kind == target::BUTTON && kept.key == "Attached/Add loose") {
            second = kept.rect;
        }
    }
    REQUIRE(second);

    context.press(rows, onLabel("Attached"));
    context.press(rows, onActionButton("Attached"));
    CHECK(attaches == 0);
    CHECK_FALSE(context.pulsed);

    context.press(rows, second->GetCenter());
    CHECK(addsLoose == 1);
    CHECK(context.pulsed);
}

TEST_CASE("Controls labelled: an action's second button disabled alone runs nothing, while its main button and its row run the action")
{
    TestContext context;
    std::size_t stop = 0;
    int starts = 0;
    int stops = 0;
    const auto startText = [](int) {
        return std::string("Start");
    };
    const auto rows = [&] {
        const auto quest = labelledAction("Quest", stop, { .buttonText = startText, .secondText = "Stop", .secondDisabled = true });
        starts += quest.amount ? 1 : 0;
        stops += quest.second ? 1 : 0;
    };
    context.frame(rows);
    std::optional<ImRect> second;
    for (const auto& kept : targets().targets()) {
        if (kept.kind == target::BUTTON && kept.key == "Quest/Stop") {
            second = kept.rect;
        }
    }
    REQUIRE(second);

    context.press(rows, second->GetCenter());
    CHECK(stops == 0);
    context.press(rows, onActionButton("Quest"));
    CHECK(starts == 1);
    CHECK(context.pulsed);
}

TEST_CASE("Controls labelled: a plain action's row not pressed on the whole row runs only on its button, with a second button or not")
{
    TestContext context;
    std::size_t stop = 0;
    int goes = 0;
    int discovers = 0;
    const auto goText = [](int) {
        return std::string("Go");
    };
    const auto rows = [&] {
        const auto alone = labelledAction("Alone", stop, { .buttonText = goText, .wholeRow = false });
        goes += alone.amount ? 1 : 0;
        const auto paired = labelledAction("Paired", stop, { .buttonText = goText, .secondText = "Discover", .wholeRow = false });
        goes += paired.amount ? 1 : 0;
        discovers += paired.second ? 1 : 0;
    };
    context.frame(rows);

    context.press(rows, onLabel("Alone"));
    context.press(rows, onLabel("Paired"));
    CHECK(goes == 0);
    CHECK_FALSE(context.pulsed);

    context.press(rows, onActionButton("Alone"));
    context.press(rows, onActionButton("Paired"));
    CHECK(goes == 2);
    CHECK(discovers == 0);
}

TEST_CASE("Controls labelled: an action's row in the error tone is pressed as any, its button outlined in the error color")
{
    TestContext context;
    std::size_t stop = 0;
    int runs = 0;
    std::vector<ImU32> colors;
    const auto rows = [&] {
        auto* drawList = ImGui::GetWindowDrawList();
        const int first = drawList->VtxBuffer.Size;
        const auto pressed = labelledAction("Remove every item",
            stop,
            { .buttonText =
                    [](int) {
                        return std::string("Remove");
                    } },
            { .tone = Tone::Error });
        runs += pressed.amount ? 1 : 0;
        colors.clear();
        for (int i = first; i < drawList->VtxBuffer.Size; ++i) {
            colors.push_back(drawList->VtxBuffer[i].col);
        }
    };
    context.frame(rows);
    CHECK(std::ranges::find(colors, ImGui::GetColorU32(get().colors().error)) != colors.end());

    context.press(rows, onLabel("Remove every item"));
    CHECK(runs == 1);
    CHECK(context.pulsed);
}

TEST_CASE("Controls labelled: an action's detail stands muted before its button, the label cut before it so it shows")
{
    TestContext context;
    const std::string longLabel(200, 'W');
    std::string_view label = "Combat test";
    std::string_view detail = "6 Dec 09:41";
    // the x of the last row's vertices in the muted color: the detail's alone
    std::vector<float> mutedXs;
    float labelRight = 0.0f;
    const auto rows = [&] {
        auto* drawList = ImGui::GetWindowDrawList();
        const int first = drawList->VtxBuffer.Size;
        std::size_t stop = 0;
        labelledAction(label,
            stop,
            { .buttonText =
                    [](int) {
                        return std::string("Load");
                    },
                .detail = detail },
            { .tone = Tone::Error });
        mutedXs.clear();
        labelRight = 0.0f;
        for (int i = first; i < drawList->VtxBuffer.Size; ++i) {
            const auto& vertex = drawList->VtxBuffer[i];
            if (vertex.col == ImGui::GetColorU32(get().colors().muted)) {
                mutedXs.push_back(vertex.pos.x);
            } else if (vertex.col == ImGui::GetColorU32(ImGuiCol_Text)) {
                labelRight = (std::max)(labelRight, vertex.pos.x);
            }
        }
    };
    const auto& theme = get().theme();
    const auto buttonLeft = [&] {
        constexpr SliderLayout LAYOUT;
        return rowOf(label).Max.x - LAYOUT.valueWidth;
    };

    context.frame(rows);
    REQUIRE_FALSE(mutedXs.empty());
    const float labelEnd = rowOf(label).Min.x + headingTextInset() + textWidth(label);
    CHECK((std::ranges::min)(mutedXs) >= labelEnd);
    CHECK((std::ranges::max)(mutedXs) <= buttonLeft() - theme.space3 + 0.5f);

    // a label too long for the row is cut before the detail, which still ends before the button
    label = longLabel;
    context.frame(rows);
    REQUIRE_FALSE(mutedXs.empty());
    CHECK((std::ranges::max)(mutedXs) <= buttonLeft() - theme.space3 + 0.5f);
    CHECK(labelRight <= (std::ranges::min)(mutedXs));

    // no detail, nothing muted
    detail = {};
    context.frame(rows);
    CHECK(mutedXs.empty());
}

TEST_CASE("Controls labelled: a long press on an action's button types an exact amount, and runs nothing as it is let go")
{
    TestContext context;
    constexpr std::array STOPS{ 1, 10, 100 };
    std::size_t stop = 0;
    int runs = 0;
    bool typing = false;
    const auto rows = [&] {
        const auto pressed = labelledAction("Add", stop, { .stops = STOPS, .buttonText = addText, .exact = true });
        runs += pressed.amount ? 1 : 0;
        typing = pressed.typing;
    };
    context.frame(rows);
    const auto at = onActionButton("Add");
    context.frame(rows, at);
    // held past the long press, at 90 frames a second
    for (int frame = 0; frame < 60; ++frame) {
        context.frame(rows, at, true);
    }
    context.frame(rows, at);

    CHECK(runs == 0);
    CHECK(typing);
    CHECK(get().endTextEdit());
}

TEST_CASE("Controls labelled: a dropdown's list has its extras, and tells the option the ray is on")
{
    TestContext context;
    constexpr std::array<std::string_view, 3> OPTIONS{ "All", "  Weapons", "  Armor" };
    constexpr std::array<std::string_view, 3> COUNTS{ "20", "12", "8" };
    std::size_t chosen = 1;
    std::optional<std::size_t> pointed;
    const auto rows = [&] {
        labelledDropdown("Type", chosen, OPTIONS, { .key = "items.type" }, { .details = COUNTS, .ruleAfter = 0 }, &pointed);
    };
    context.frame(rows);
    context.press(rows, onLabel("items.type"));
    REQUIRE(get().isListOpen());

    ImRect armor;
    context.frame(rows);
    for (const auto& kept : targets().targets()) {
        if (kept.kind == target::OPTION && kept.key == "  Armor") {
            armor = kept.rect;
        }
    }
    REQUIRE(armor.GetWidth() > 0.0f);
    context.frame(rows, armor.GetCenter());
    context.frame(rows, armor.GetCenter());
    CHECK(pointed == std::optional<std::size_t>(2));

    context.frame(rows, armor.GetCenter(), true);
    context.frame(rows, armor.GetCenter());
    CHECK(chosen == 2);
}
