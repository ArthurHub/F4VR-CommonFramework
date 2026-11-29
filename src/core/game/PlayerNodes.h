#pragma once

#include "GameUtils.h"

// The player and its nodes. The ones that read the player's 3D (getEquippedWeaponData, getCommonNode, getWeaponNode,
// getCameraPosition and VRPlayerNodes.h's) do not check for it: call them while isPlayerLoaded() is true.
namespace f4cf::game
{
    inline RE::PlayerCharacter* getPlayer()
    {
        return RE::PlayerCharacter::GetSingleton();
    }

    /**
     * Whether the player's 3D is loaded, and its nodes with it: false at the main menu and while a game loads. A mod's
     * onFrameUpdate runs on every frame, these too, so it checks this before it reads the player.
     */
    inline bool isPlayerLoaded()
    {
        const auto player = getPlayer();
        return player && player->loadedData;
    }

    inline RE::NiNode* getWorldRootNode()
    {
        const auto player = getPlayer();
        if (!player || !player->loadedData || !player->loadedData->data3D) {
            return nullptr;
        }
        return player->loadedData->data3D->IsNode();
    }

    inline RE::NiNode* getRootNode()
    {
        const auto root = getWorldRootNode();
        if (!root || root->children.empty()) {
            return nullptr;
        }
        return root->children[0] ? root->children[0]->IsNode() : nullptr;
    }

    inline RE::NiNode* getFirstPersonSkeleton()
    {
        const auto player = getPlayer();
        return player ? player->firstPerson3D.get() : nullptr;
    }

    inline RE::EquippedWeaponData* getEquippedWeaponData()
    {
        const auto* process = getPlayer()->currentProcess;
        const auto* middleHigh = process ? process->middleHigh : nullptr;
        if (!middleHigh || middleHigh->equippedItems.empty()) {
            return nullptr;
        }
        return static_cast<RE::EquippedWeaponData*>(middleHigh->equippedItems[0].data.get());
    }

    inline RE::NiNode* getCommonNode()
    {
        return RE::NiNodeUtils::FindNode(getRootNode(), "COM");
    }

    inline RE::NiNode* getWeaponNode()
    {
        return RE::NiNodeUtils::FindNode(getFirstPersonSkeleton(), "Weapon");
    }

    inline RE::PlayerCamera* getPlayerCamera()
    {
        return RE::PlayerCamera::GetSingleton();
    }

    inline RE::NiPoint3 getCameraPosition()
    {
        return getPlayerCamera()->cameraRoot->world.translate;
    }

}
