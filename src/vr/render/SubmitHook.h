#pragma once

// VR's draw host: the OpenVR Submit hook and the player-space pass, behind the draw-callback API of DrawHost.h.
#include "core/render/DrawHost.h"

namespace f4cf::render::internal
{
    /**
     * Record the calling thread as the game thread, for the Submit hook's check of the thread it is called on.
     * The framework calls it from its first frame (GameRuntimeVR.cpp).
     */
    void noteGameThread();
}
