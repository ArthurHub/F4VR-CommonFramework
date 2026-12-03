#include "ImGuiSettings.h"

#include <algorithm>

namespace
{
    // VR resamples a quad as the headset sees it; flat draws a canvas 1:1 unless the mod scales it
#ifdef ENABLE_FALLOUT_VR
    float s_supersample = 1.5f;
#else
    float s_supersample = 1.0f;
#endif
}

namespace f4cf::imgui
{
    void setSupersample(const float factor)
    {
        s_supersample = std::clamp(factor, MIN_SUPERSAMPLE, MAX_SUPERSAMPLE);
    }
}

namespace f4cf::imgui::internal
{
    float supersample()
    {
        return s_supersample;
    }
}
