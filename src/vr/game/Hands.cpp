#include "Hands.h"

#include "VRPlayerNodes.h"

namespace f4cf::game
{
    /**
     * Is the given hand is player primary hand.
     */
    bool isPrimaryHand(const input::Hand hand)
    {
        switch (hand) {
        case input::Hand::Primary:
            return true;
        case input::Hand::Offhand:
            return false;
        case input::Hand::Right:
            return !RE::VRSettings::IsLeftHandedMode();
        case input::Hand::Left:
            return RE::VRSettings::IsLeftHandedMode();
        default:
            return true;
        }
    }

    /**
     * Set the visibility of controller wand.
     */
    void setWandsVisibility(const bool show, const bool leftWand)
    {
        const auto node = leftWand ? getVRPlayerNodes()->primaryWandNode : getVRPlayerNodes()->secondaryWandNode;
        for (const auto& child : node->children) {
            if (child) {
                if (child->IsNiTriShape()) {
                    RE::NiNodeUtils::SetVisible(child.get(), show);
                    break;
                }
                if (!_stricmp(child->name.c_str(), "")) {
                    RE::NiNodeUtils::SetVisible(child.get(), show);
                    if (const auto grandChild = child->IsNode()) {
                        RE::NiNodeUtils::SetVisible(grandChild, show);
                    }
                    break;
                }
            }
        }
    }
}
