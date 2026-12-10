#include "core/imgui/PanelSurface.h"

#include "ImGuiKeyboard.h"
#include "ImGuiPointer.h"
#include "ImGuiThemeVR.h"
#include "PanelResizeLogic.h"
#include "UIImGuiPanel.h"
#include "core/ModBase.h"
#include "core/common/MatrixUtils.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Controls.h"
#include "vr/input/VRControllersManager.h"
#include "vr/vrui/UIButtonPanel.h"
#include "vr/vrui/UIContainer.h"
#include "vr/vrui/UIManager.h"
#include "vr/vrui/UIPanelStyle.h"
#include "vr/vrui/UITextPanel.h"

namespace
{
    constexpr float WRIST_BUTTON_WIDTH = 3.0f;
    constexpr float WRIST_BUTTON_HEIGHT = 2.5f;
    constexpr float WRIST_BUTTON_TEXT_HEIGHT = 0.5f;
    constexpr float WRIST_TITLE_TEXT_HEIGHT = 0.75f;
    constexpr float WRIST_BUTTON_GAP = 0.5f;

    // the framework's icons of the wrist buttons, under the mod's `Data\Textures\<mod>`
    constexpr auto RESTORE_ICON = R"(f4cf\vrui\restore.DDS)";
    constexpr auto EXIT_ICON = R"(f4cf\vrui\exit.DDS)";

    /**
     * A name of one of the panel's elements, from the mod's, which no other mod's panel has.
     */
    std::string elementName(const char* part)
    {
        return f4cf::ModBase::get().getName() + "_" + part;
    }

    /**
     * Moves the panel in the world as its corner drag resizes it, so its top left corner stays where it was: its middle
     * moves, and turns along its curve, in its own frame, and its place in the world is moved by as much.
     */
    void followCornerResize(const std::shared_ptr<f4cf::imgui::UIImGuiPanel>& panel, const f4cf::imgui::internal::PanelSize& from, const f4cf::imgui::internal::PanelSize& to)
    {
        using f4cf::common::MatrixUtils;
        const auto place = f4cf::vrui::uiManager().getWorldPlace(panel);
        if (!place) {
            return;
        }
        const auto shift = f4cf::imgui::internal::cornerResizeShift(from, to, panel->getCurveRadius());

        RE::NiTransform local;
        local.translate = panel->getPosition();
        local.rotate = panel->getRotation();
        local.scale = panel->getScale();

        // the turn around the panel's height, as a child's rotation: each row is an axis of the child in its parent
        RE::NiTransform move;
        move.MakeIdentity();
        move.translate = RE::NiPoint3(shift.x, shift.y, shift.z);
        move.rotate.entry[0][0] = std::cos(shift.turn);
        move.rotate.entry[0][1] = std::sin(shift.turn);
        move.rotate.entry[1][0] = -std::sin(shift.turn);
        move.rotate.entry[1][1] = std::cos(shift.turn);

        // the panel where the drag has it, and the place it is there from: its own position and rotation undone
        const RE::NiTransform moved = MatrixUtils::localToWorldTransform(MatrixUtils::localToWorldTransform(place->world, local), move);
        RE::NiTransform identity;
        identity.MakeIdentity();
        f4cf::vrui::uiManager().setWorldPlace(panel, MatrixUtils::localToWorldTransform(moved, MatrixUtils::worldToLocalTransform(local, identity)));
    }
}

namespace f4cf::imgui
{
    /**
     * Puts the panel in front of the player and leaves it there, as a dedicated, interactive ImGui panel: at its size
     * it needs a texture of its own, and a list or a dialog it opens stays inside it. A panel that followed the head
     * would move under the ray. Past the recenter distance it does what the settings' walkAway says, and the wrist
     * buttons are made with it, hidden.
     */
    void PanelSurface::open(PanelContent content, const PanelSettings& settings)
    {
        _content = std::move(content);
        _panel = std::make_shared<UIImGuiPanel>(elementName("Panel"), settings.width, settings.height);
        // dedicated first, as the most a corner drag may size it is its own texture's
        _panel->setDedicated(true);
        _panel->setInteractive(true);
        applyLook(settings);
        _panel->setContent(_content.draw);
        vrui::uiManager().attachPresetToWorldAtHMD(_panel, settings.recenterDistance, walkedAwayHandler(settings.walkAway));
        createWristButtons();
    }

    /**
     * What the UI manager calls as the player walks away from the panel: none to recenter it, which it does itself, or
     * the mod's minimize or Exit, which it is told of mid-frame, as of a press.
     */
    std::function<void()> PanelSurface::walkedAwayHandler(const PanelWalkAway walkAway)
    {
        switch (walkAway) {
        case PanelWalkAway::Minimize:
            return [this] {
                if (_content.minimizePressed) {
                    _content.minimizePressed();
                }
            };
        case PanelWalkAway::Close:
            return [this] {
                if (_content.exitPressed) {
                    _content.exitPressed();
                }
            };
        case PanelWalkAway::Recenter:
            break;
        }
        return {};
    }

    /**
     * Takes the panel and the wrist buttons out of the world.
     */
    void PanelSurface::close()
    {
        if (!_panel) {
            return;
        }
        vrui::uiManager().detachElement(_panel, true);
        vrui::uiManager().detachElement(_wristButtons, true);
        _panel.reset();
        _wristButtons.reset();
        _restoreButton.reset();
        _exitButton.reset();
    }

    /**
     * Shows the panel again, put in front of the player wherever it was left, or hides it as it is.
     */
    void PanelSurface::setPanelShown(const bool shown)
    {
        if (shown) {
            vrui::uiManager().recenterWorldElement(_panel);
        }
        _panel->setVisibility(shown);
    }

    /**
     * Shows or hides the wrist buttons, which stand in for the minimized panel. Their words are looked up as they show, so
     * they follow a change of the menu's language.
     */
    void PanelSurface::setMinimizedShown(const bool shown)
    {
        if (shown) {
            _restoreButton->setBottomText(common::text("f4cf.wrist.restore"));
            _exitButton->setBottomText(common::text("f4cf.wrist.exit"));
        }
        _wristButtons->setVisibility(shown);
    }

    void PanelSurface::recenter()
    {
        vrui::uiManager().recenterWorldElement(_panel);
    }

    /**
     * Gives the panel the look of the theme that is set, its size and scale, its place from where it was put in front of
     * the player, its curve, and how it is moved; and the keyboard Back as its close binding. The place is from where the
     * panel is now, also after a hand moved it. The canvas follows the size at its next frame, with as many pixels per
     * unit. The curve's radius is in the panel's own units, so the curve is the same at any scale and distance.
     */
    void PanelSurface::applyLook(const PanelSettings& settings)
    {
        _settings = settings;
        _panel->setStyle(panelStyle(controls::get().theme()));
        _panel->setSize(settings.width, settings.height);
        _panel->setScale(settings.scale);
        _panel->setPosition(0, settings.distance, settings.elevation);
        _panel->setRotation(common::MatrixUtils::getMatrixFromEulerAnglesDegrees(settings.tilt, 0, 0));
        _panel->setCurveRadius(settings.curve * settings.distance / settings.scale);
        vrui::uiManager().setWorldMoveBinding(settings.moveBinding);
        vrui::uiManager().setWorldMoveSmoothing(settings.moveSmoothing);
        keyboard().setCloseBinding(settings.backBinding);
        if (_content.panelResized) {
            _panel->setCornerResize({ .minWidth = settings.minWidth,
                .minHeight = settings.minHeight,
                .maxWidth = settings.maxWidth,
                .maxHeight = settings.maxHeight,
                .resizing =
                    [this](const float fromWidth, const float fromHeight, const float toWidth, const float toHeight) {
                        followCornerResize(_panel, { .width = fromWidth, .height = fromHeight }, { .width = toWidth, .height = toHeight });
                    },
                .resized =
                    [this](const float width, const float height) {
                        _settings.width = width;
                        _settings.height = height;
                        _content.panelResized(width, height);
                    },
                .allowed =
                    [this] {
                        return !_content.keyAwaited || !_content.keyAwaited();
                    } });
        }
    }

    /**
     * A press of Back on the hand that points at the panel, either hand, whose wand is the UI's then: the game does not
     * get the press, and a press while the player looks away is the game's. While the framework's keyboard is open, Back
     * is its close binding, which closes it as Done does, and not a step of the panel.
     */
    bool PanelSurface::backPressed() const
    {
        const auto& pointer = imgui::pointer().state();
        if (!_panel || keyboard().isOpen() || !pointer.canvas) {
            return false;
        }
        return input::controllers().check(_settings.backBinding, pointer.primaryHand ? input::Hand::Primary : input::Hand::Offhand);
    }

    /**
     * The buttons on the offhand wrist under the panel's title, which show only while the panel is minimized: Restore
     * and Exit, whose presses the mod is told of.
     */
    void PanelSurface::createWristButtons()
    {
        using namespace vrui;
        _restoreButton = std::make_shared<UIButtonPanel>(elementName("RestoreButton"), WRIST_BUTTON_WIDTH, WRIST_BUTTON_HEIGHT);
        _restoreButton->setTextHeight(WRIST_BUTTON_TEXT_HEIGHT);
        _restoreButton->setImage(RESTORE_ICON);
        _restoreButton->setOnPressHandler([this](UIButtonPanel*) {
            if (_content.restorePressed) {
                _content.restorePressed();
            }
        });

        _exitButton = std::make_shared<UIButtonPanel>(elementName("ExitButton"), WRIST_BUTTON_WIDTH, WRIST_BUTTON_HEIGHT);
        _exitButton->setTextHeight(WRIST_BUTTON_TEXT_HEIGHT);
        _exitButton->setImage(EXIT_ICON);
        _exitButton->setOnPressHandler([this](UIButtonPanel*) {
            if (_content.exitPressed) {
                _content.exitPressed();
            }
        });

        const auto buttons = std::make_shared<UIContainer>(elementName("WristButtonRow"), UIContainerLayout::HorizontalCenter, WRIST_BUTTON_GAP);
        buttons->addElement(_restoreButton);
        buttons->addElement(_exitButton);

        const auto title = std::make_shared<UITextPanel>(elementName("WristTitle"));
        title->setStyle(UIPanelStyle{ .color = F4CF_PANEL_STYLE.color });
        title->setTextHeight(WRIST_TITLE_TEXT_HEIGHT);
        title->setContent([this](std::vector<TextRow>& rows) {
            rows.emplace_back(_content.wristTitle, std::nullopt, render::TextDecoration::Underline);
        });

        // the title over the buttons: a column stacks its rows from the bottom up
        _wristButtons = std::make_shared<UIContainer>(elementName("WristButtons"), UIContainerLayout::VerticalUp, WRIST_BUTTON_GAP);
        _wristButtons->addElement(buttons);
        _wristButtons->addElement(title);
        _wristButtons->setVisibility(false);
        vrui::uiManager().attachPresetToOffhandWrist(_wristButtons, common::MatrixUtils::getTransform(0, 0, 0, 0, 0, 0));
    }
}
