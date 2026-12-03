#pragma once

#include "core/game/PlayerNodes.h"

namespace f4cf::game
{
    /**
     * The VR node table at PlayerCharacter + 0x6E0, typed by CommonLibF4 as a real PlayerCharacter member,
     * so the offsets are checked by the compiler rather than by a cast.
     */
    inline RE::VRPlayerNodes* getVRPlayerNodes()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player ? &player->vrNodes : nullptr;
    }

    inline RE::NiNode* getPrimaryWandNode()
    {
        return RE::NiNodeUtils::FindNode(getVRPlayerNodes()->primaryUIAttachNode, "world_primaryWand.nif");
    }

    /**
     * The throwable weapon is attached to the melee node but only exists if the player is actively throwing the weapon.
     * @return found throwable node or nullptr if not
     */
    inline RE::NiNode* getThrowableWeaponNode()
    {
        const auto meleeNode = getVRPlayerNodes()->primaryMeleeWeaponOffsetNode;
        return !meleeNode->children.empty() ? meleeNode->children[0]->IsNode() : nullptr;
    }

    inline RE::NiNode* getOffhandWandNode()
    {
        return getVRPlayerNodes()->secondaryWandNode;
    }

    inline RE::NiNode* getPrimaryHandWandNode()
    {
        return getVRPlayerNodes()->primaryWandNode;
    }
}
