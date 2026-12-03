#pragma once

#include <DirectXMath.h>

namespace f4cf::render
{
    /**
     * Per-frame stereo camera constants, uploaded to vertex-shader register b0 by the Submit hook
     * host before it invokes any draw callback: the engine's own per-eye view-projection matrices
     * and the world -> VR-origin offsets it used to render the frame being submitted. Drawing
     * world-space geometry through these lands it exactly where the game drew the world, with the
     * HMD pose already baked in - no OpenVR pose math on the render path (querying OpenVR from a
     * Submit hook double-drives vrclient and is what forces other overlays to stand down).
     */
    struct alignas(16) StereoCameraConstants
    {
        DirectX::XMMATRIX viewProj[2];
        DirectX::XMFLOAT4 posAdjust[2];
    };

    /**
     * Read the engine's per-eye view-projection + posAdjust for the frame being submitted. False
     * when the camera globals are not populated yet.
     */
    bool getStereoCameraConstants(StereoCameraConstants& out);
}
