#include "core/perf/FrameSampler.h"

// Flat's side of the frame sampler: no compositor, so the frame interval is all there is.
namespace f4cf::perf::internal
{
    void sampleCompositor(std::chrono::steady_clock::time_point, bool, bool, bool)
    {}
}
