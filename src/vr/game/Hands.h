#pragma once

#include "core/input/InputBinding.h"

namespace f4cf::game
{
    bool isPrimaryHand(const input::Hand hand);
    void setWandsVisibility(bool show, bool leftWand);
}
