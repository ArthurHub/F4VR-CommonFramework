#include "FrameSampler.h"

#include <algorithm>
#include <chrono>

#include "FrameContext.h"
#include "Perf.h"
#include "Tracy.h"

namespace f4cf::perf::internal
{
    namespace
    {
        using Clock = std::chrono::steady_clock;
    }

    void sampleFrame()
    {
        static bool previousFrameSampled = false;
        static Clock::time_point previousFrame{};
        const bool recording = isEnabled();
        const bool plotting = isTracyConnected();
        if (!recording && !plotting) {
            previousFrameSampled = false;
            return;
        }
        // what measuring the frame costs it
        F4CF_PERF_FUNCTION();
        const bool resumed = !previousFrameSampled;
        const auto now = Clock::now();
        // an interval only between two frames that were both sampled, so switching sampling on doesn't add one spanning
        // the whole time it was off
        if (previousFrameSampled) {
            const auto interval = now - previousFrame;
            if (recording) {
                recordFrameInterval(interval);
            }
            if (plotting) {
                tracyPlot("frame.intervalMs", std::chrono::duration<double, std::milli>(interval).count());
            }
        }
        previousFrame = now;
        previousFrameSampled = true;

        sampleCompositor(now, recording, plotting, resumed);
    }
}
