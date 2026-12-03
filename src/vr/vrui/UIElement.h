#pragma once

#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "UIFrameUpdateContext.h"
#include "UISkeletonHandler.h"
#include "core/common/Quaternion.h"

namespace f4cf::vrui
{
    struct UISize
    {
        float width;
        float height;

        UISize(const float width, const float height)
            : width(width),
              height(height)
        {}
    };

    /**
     * Space between an element's content and its own edge, one value per side, in vrui units.
     *
     * The two shapes that come up most have named constructors, because a bare pair of floats leaves
     * the reader guessing which of them is which:
     *
     *     UIPadding::all(0.2f)                 // the same on every side
     *     UIPadding::symmetric(0.15f, 0.3f)    // 0.15 above and below, 0.3 either side
     *     UIPadding{ 0.1f, 0.3f, 0.2f, 0.3f }  // top, right, bottom, left - CSS order
     */
    struct UIPadding
    {
        float top = 0.0f;
        float right = 0.0f;
        float bottom = 0.0f;
        float left = 0.0f;

        /**
         * The same padding on every side.
         */
        static constexpr UIPadding all(const float units)
        {
            return { units, units, units, units };
        }

        /**
         * One value above and below, another to the left and right.
         */
        static constexpr UIPadding symmetric(const float vertical, const float horizontal)
        {
            return { vertical, horizontal, vertical, horizontal };
        }
    };

    /**
     * What a pressable keeps between frames about the finger it is tested against, see UIElement::updateFinger.
     */
    struct UIFingerState
    {
        // the hand the finger belongs to: true for the primary hand
        bool primaryHand = false;

        // the finger interacts with the pressable: its hand points, and it can push the pressable
        bool interacting = false;

        // the furthest in front of the pressable the finger got on its way out from behind it
        float frontPeak = 0.0f;
    };

    class UIElement
    {
    public:
        explicit UIElement(std::string name = "NoName");
        virtual ~UIElement() = default;
        virtual std::string toString() const;

        /**
         * Set the position of the UI element relative to the parent.
         * @param x horizontal: positive-right, negative-left
         * @param y depth: positive-forward, negative-backward
         * @param z vertical: positive-up, negative-down
         */
        void setPosition(const float x, const float y, const float z);
        void updatePosition(const float x, const float y, const float z);
        const RE::NiPoint3& getPosition() const;

        /**
         * Turn the element relative to its parent; for a root, relative to the node it is attached to.
         * Everything under the element turns with it, around the element's own position.
         * Containers lay their children out as if none of them is turned.
         * @param rotation as NiTransform holds it, e.g. from MatrixUtils::getMatrixFromEulerAnglesDegrees
         */
        void setRotation(const RE::NiMatrix3& rotation);
        const RE::NiMatrix3& getRotation() const;

        /**
         * A transform a root starts from, before its own position and rotation: it moves the root from its
         * attach node to somewhere else, such as the forearm, and the root is then placed and turned from there.
         * Set by the framework for a preset that follows something other than the attach node.
         */
        void setBaseTransform(const RE::NiTransform& base);

        float getScale() const;
        void setScale(const float scale);

        bool isVisible() const;
        void setVisibility(const bool visible);

        const UISize& getSize() const;
        void setSize(const UISize size);
        void setSize(const float width, const float height);

        UIElement* getParent() const;
        void setParent(UIElement* parent);

        // Internal:
        virtual void onLayoutUpdate(UIFrameUpdateContext*)
        {}

        // Internal: Handle UI interaction code on each frame of the game.
        virtual void onFrameUpdate(UIFrameUpdateContext* context) = 0;

        bool calcVisibility() const;
        float calcScale() const;
        UISize calcSize() const;

    protected:
        virtual RE::NiTransform calculateTransform() const;

        virtual void onPressEventFired(UIElement*, UIFrameUpdateContext*)
        {}

        void onPressEventFiredPropagate(UIElement* element, UIFrameUpdateContext* context);

        UIInteractionFinger getInteractionFingerTip(const RE::NiPoint3& worldPosition, std::optional<bool> keepPrimaryHand) const;
        RE::NiPoint3 updateFinger(UIFingerState& state, UIFrameUpdateContext* context, const RE::NiPoint3& worldPosition, const RE::NiPoint3& worldForward) const;
        virtual void onStateChanged(UIElement* element);

        // Attach the UI element to the given game node.
        virtual void attachToNode(RE::NiNode* attachNode);
        virtual void detachFromAttachedNode(bool releaseSafe);

        /**
         * The dev-layout lines of a tree, in the order of the tree: for each element its path, which is the
         * names from the root down to it joined by dots, and its fields.
         */
        using DevLayoutLines = std::vector<std::pair<std::string, std::string>>;

        virtual void writeDevLayoutProperties(const std::string& namePrefix, DevLayoutLines& lines) const;
        virtual void readDevLayoutProperties(const std::string& namePrefix, const std::map<std::string, std::string>& propertiesMap);

        /**
         * One dev-layout line split into its named fields: "Pos:(1,2,3), Scale:(1)" holds Pos -> {1, 2, 3}
         * and Scale -> {1}.
         */
        using DevLayoutFields = std::map<std::string, std::vector<float>, std::less<>>;

        virtual void writeDevLayoutFields(std::string& line) const;

        /**
         * The fields every element starts its line with: Pos, Rot as degrees around x, y and z, and Scale.
         */
        void writeDevLayoutPlacementFields(std::string& line) const;

        /**
         * Apply the dev-layout fields this element knows. A field that is missing, or has the wrong number of
         * values, is left alone, so a field deleted from the line simply stops being applied. An override
         * calls its base first.
         */
        virtual void readDevLayoutFields(const DevLayoutFields& fields);

        static DevLayoutFields parseDevLayoutFields(std::string_view line);

        // friendly name used for debugging and dev-config-layout
        std::string _name;

        UIElement* _parent = nullptr;
        RE::NiTransform _transform;

        // where a root starts from, relative to its attach node; identity unless a preset sets it
        RE::NiTransform _baseTransform;
        bool _visible = true;

        // the width (x) and height (y) of the widget
        UISize _size = UISize(0, 0);

        // Game node the main node is attached to
        RE::NiPointer<RE::NiNode> _attachNode = nullptr;

        // Used to allow hiding attachToNode, detachFromAttachedNode from public API
        friend class UIManager;
        friend class UIContainer;

        // Writes the dev-layout lines of the attached trees and reads them back
        friend class UIDevLayout;
    };
}
