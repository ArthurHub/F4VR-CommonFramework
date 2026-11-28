#include "BindingPrompt.h"

#include <cctype>
#include <format>

#include "core/game/F4VRUtils.h"

namespace f4cf::vrui
{
    namespace
    {
        /**
         * Which physical controller a hand names: Left and Right as given, Primary and Offhand resolved by
         * the player's handedness, which is what swaps a left-handed player's prompts over. Any is drawn on
         * the primary hand's controller, as no icon shows both.
         */
        bool isRightController(const input::Hand hand)
        {
            switch (hand) {
            case input::Hand::Left:
                return false;
            case input::Hand::Right:
                return true;
            case input::Hand::Offhand:
                return RE::VRSettings::IsLeftHandedMode();
            case input::Hand::Primary:
            case input::Hand::Any:
            default:
                return !RE::VRSettings::IsLeftHandedMode();
            }
        }

        /**
         * A hand in words, as a prompt with no icon names it: the controller it is on, or ANY for either.
         */
        std::string_view handLabel(const input::Hand hand)
        {
            if (hand == input::Hand::Any) {
                return "ANY";
            }
            return isRightController(hand) ? "RIGHT" : "LEFT";
        }

        /**
         * What a button is called on that controller, as the controller itself prints it: the runtime's A
         * and B are marked A and B on the right one but X and Y on the left. Empty for a button no icon is
         * drawn for.
         */
        std::string_view buttonName(const vr::EVRButtonId button, const bool rightController)
        {
            switch (button) {
            case vr::k_EButton_A:
                return rightController ? "a" : "x";
            case vr::k_EButton_ApplicationMenu:
                return rightController ? "b" : "y";
            case vr::k_EButton_Grip:
                return "grip";
            case vr::k_EButton_SteamVR_Trigger:
                return "trigger";
            case vr::k_EButton_SteamVR_Touchpad:
                return "thumbstick";
            default:
                return {};
            }
        }

        /**
         * The part of an icon's name that says how the button is worked, for the activation types drawn
         * with a mark - a long press, a hold, a double press, a release, a touch - and nothing for a press
         * and a tap, which show the button alone.
         */
        std::string_view activationPrefix(const input::ActivationType type)
        {
            switch (type) {
            case input::ActivationType::HoldDown:
                return "hold-";
            case input::ActivationType::LongPress:
                return "longpress-";
            case input::ActivationType::DoublePress:
                return "double-";
            case input::ActivationType::Release:
                return "release-";
            case input::ActivationType::Touch:
                return "touch-";
            default:
                return {};
            }
        }

        /**
         * The controller an icon's name starts with, for the icons drawn per hand.
         */
        std::string_view handName(const bool rightController)
        {
            return rightController ? "right" : "left";
        }

        /**
         * A thumbstick direction as an icon's name ends with it: a push's one way, or the stick moved every
         * way (move) or along one axis, drawn with arrowheads around its rim.
         */
        std::string_view directionIconName(const input::Direction direction)
        {
            switch (direction) {
            case input::Direction::Down:
                return "down";
            case input::Direction::Left:
                return "left";
            case input::Direction::Right:
                return "right";
            case input::Direction::Any:
                return "move";
            case input::Direction::UpDown:
                return "updown";
            case input::Direction::RightLeft:
                return "rightleft";
            case input::Direction::Up:
            default:
                return "up";
            }
        }

        /**
         * The icon of a button on a controller worked as `type`: the letters pressed or tapped are drawn
         * without a hand in their names (x, y, a, b), as the letter says which controller it is on, and
         * everything else is <hand>-[<how>-]<button>. Empty for the system button, which has no icon.
         */
        std::string buttonIconPath(const vr::EVRButtonId button, const bool right, const input::ActivationType type)
        {
            const std::string_view name = buttonName(button, right);
            if (name.empty()) {
                return {};
            }
            const std::string_view prefix = activationPrefix(type);
            if (prefix.empty() && name.size() == 1) {
                return std::format("{}{}.dds", BINDING_ICONS_DIR, name);
            }
            return std::format("{}{}-{}{}.dds", BINDING_ICONS_DIR, handName(right), prefix, name);
        }

        /**
         * A thumbstick direction in words, for a prompt with no icon.
         */
        std::string_view directionName(const input::Direction direction)
        {
            switch (direction) {
            case input::Direction::Down:
                return "DOWN";
            case input::Direction::Left:
                return "LEFT";
            case input::Direction::Right:
                return "RIGHT";
            case input::Direction::Any:
                return "MOVE";
            case input::Direction::UpDown:
                return "UP/DOWN";
            case input::Direction::RightLeft:
                return "LEFT/RIGHT";
            case input::Direction::Up:
            default:
                return "UP";
            }
        }

        /**
         * The axis a direction is pushed on, in words: what a stick prompt names before its direction.
         */
        std::string_view axisName(const input::Axis axis)
        {
            switch (axis) {
            case input::Axis::Trigger:
                return "TRIGGER";
            case input::Axis::Grip:
                return "GRIP";
            case input::Axis::Thumbstick:
            default:
                return "THUMBSTICK";
            }
        }

        /**
         * How a button must be worked, in words, in the config's own terms - a tap is a TAP - so a player
         * reading a prompt with no icon can find it in the config.
         */
        std::string_view activationName(const input::ActivationType type)
        {
            switch (type) {
            case input::ActivationType::Touch:
                return "TOUCH";
            case input::ActivationType::HoldDown:
                return "HOLD";
            case input::ActivationType::Release:
                return "RELEASE";
            case input::ActivationType::Tap:
                return "TAP";
            case input::ActivationType::LongPress:
                return "LONG PRESS";
            case input::ActivationType::DoublePress:
                return "DOUBLE PRESS";
            case input::ActivationType::Press:
            default:
                return "PRESS";
            }
        }

        /**
         * A button in words, as the controller prints it: the letters as letters, the rest by name, and the
         * system button - which has no icon either - as "SYSTEM".
         */
        std::string buttonLabel(const vr::EVRButtonId button, const bool rightController)
        {
            const std::string_view name = buttonName(button, rightController);
            if (name.empty()) {
                return "SYSTEM";
            }
            std::string label(name);
            for (char& c : label) {
                c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            }
            return label;
        }
    }

    /**
     * A binding names a hand and a button the way the config does; the icons are drawn for physical
     * controllers, so both are resolved here:
     *
     * - Primary / Offhand become the left or right controller by the player's handedness, so a left-handed
     *   player's prompts are mirrored with their controllers. Any is drawn as Primary, and bindingLabel
     *   says ANY.
     * - A button is drawn as the controller PRINTS it: the button the runtime calls A is marked A on the
     *   right controller and X on the left, and likewise B and Y. So "offhand press a" shows an X for a
     *   right-handed player.
     * - Press and Tap show the button alone, and every other way of working it the button with its mark: a
     *   clock (a long press), an arrow down onto a bar (a hold), 2x (a double press), an arrow up off a bar
     *   (a release), ripples (a touch).
     * - A thumbstick push shows the thumbstick with that direction's arrow; the stick moved any way or along
     *   one axis (Any, UpDown, RightLeft) shows it with arrowheads around its rim, so it never reads as a
     *   push. A pull of the trigger or the grip axis shows that button alone.
     *
     * Empty for what no one icon shows: a chord (see bindingIconPaths), the system button, an axis other
     * than those three, and a disabled binding.
     */
    std::string bindingIconPath(const input::InputBinding& binding)
    {
        if (!binding.isEnabled() || binding.modifier) {
            return {};
        }

        const bool right = isRightController(binding.hand);
        if (binding.type == input::ActivationType::AxisDirection) {
            switch (binding.axis) {
            case input::Axis::Thumbstick:
                return std::format("{}{}-thumbstick-{}.dds", BINDING_ICONS_DIR, handName(right), directionIconName(binding.direction));
            case input::Axis::Trigger:
                return std::format("{}{}-trigger.dds", BINDING_ICONS_DIR, handName(right));
            case input::Axis::Grip:
                return std::format("{}{}-grip.dds", BINDING_ICONS_DIR, handName(right));
            default:
                return {};
            }
        }
        return buttonIconPath(binding.button, right, binding.type);
    }

    /**
     * The binding's own icon, as bindingIconPath draws it with no modifier, and a chord's modifier after it
     * as a press of that button on its controller: the binding's own when the modifier names no hand.
     */
    std::vector<std::string> bindingIconPaths(const input::InputBinding& binding)
    {
        if (!binding.modifier) {
            std::string icon = bindingIconPath(binding);
            return icon.empty() ? std::vector<std::string>{} : std::vector{ std::move(icon) };
        }

        input::InputBinding alone = binding;
        alone.modifier.reset();
        std::string icon = bindingIconPath(alone);
        std::string modifierIcon = buttonIconPath(binding.modifier->button, isRightController(binding.modifier->hand.value_or(binding.hand)), input::ActivationType::Press);
        if (icon.empty() || modifierIcon.empty()) {
            return {};
        }
        return { std::move(icon), std::move(modifierIcon) };
    }

    /**
     * The hand, the button as the controller prints it, and how it is activated - resolved exactly as
     * bindingIconPath resolves them, so the words and the icons name the same physical button.
     */
    std::string bindingLabel(const input::InputBinding& binding)
    {
        if (!binding.isEnabled()) {
            return "NONE";
        }

        const bool right = isRightController(binding.hand);
        const std::string_view hand = handLabel(binding.hand);
        std::string label = binding.type == input::ActivationType::AxisDirection ? std::format("{} {} {}", hand, axisName(binding.axis), directionName(binding.direction))
                                                                                 : std::format("{} {} {}", hand, buttonLabel(binding.button, right), activationName(binding.type));

        if (binding.modifier) {
            // a modifier on the binding's own hand needs no hand of its own; one pinned elsewhere names it
            const bool modifierRight = isRightController(binding.modifier->hand.value_or(binding.hand));
            const std::string modifierButton = buttonLabel(binding.modifier->button, modifierRight);
            label += binding.modifier->hand ? std::format(" + {} {}", handLabel(*binding.modifier->hand), modifierButton) : std::format(" + {}", modifierButton);
        }
        return label;
    }

    /**
     * Two bindings read the same when they show the same icons, or the same words when neither has any.
     */
    bool samePrompt(const input::InputBinding& a, const input::InputBinding& b)
    {
        const std::vector<std::string> iconsA = bindingIconPaths(a);
        const std::vector<std::string> iconsB = bindingIconPaths(b);
        // with icons on either side the icons decide, since two bindings can read the same there while
        // their words differ (a press and a tap are one picture); with neither, the words are the prompt
        return iconsA.empty() && iconsB.empty() ? bindingLabel(a) == bindingLabel(b) : iconsA == iconsB;
    }

    /**
     * The icons when they exist, a chord's joined by " + ", else the binding in words, so a prompt says
     * something either way.
     */
    void appendBindingPrompt(std::vector<TextSpan>& spans, const input::InputBinding& binding, const BindingPromptStyle& style)
    {
        std::vector<std::string> icons = bindingIconPaths(binding);
        if (icons.empty()) {
            spans.push_back({ .text = bindingLabel(binding) });
            return;
        }
        for (std::size_t i = 0; i < icons.size(); ++i) {
            if (i > 0) {
                spans.push_back({ .text = " + " });
            }
            spans.push_back({ .image = std::move(icons[i]), .imageHeight = style.imageHeight, .tintWithText = style.tintWithText });
        }
    }
}
