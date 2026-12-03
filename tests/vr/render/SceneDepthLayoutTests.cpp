#include <catch2/catch_test_macros.hpp>

#include <cstddef>

// Windows' headers refuse any packing but the default (winnt.h asserts it), so a mod has them from its PCH before it
// includes the framework's, as here
#include <windows.h>

#include <d3d11.h>

// The header under the tightest packing a mod could leave on as it includes it: its own #pragma pack keeps the shared
// struct at the layout of x64's default packing, which every framework mod in the process reads.
#pragma pack(push, 1)
#include "vr/render/SceneDepthShared.h"
#pragma pack(pop)

using namespace f4cf::render::sceneDepth::internal;

// The layout every framework version built apart reads. A failure here is a change of the frozen ABI: a field is only
// appended, behind `size`, and these numbers are updated for it; a field moved or inserted breaks every mod already built.
TEST_CASE("SceneDepthShared: the shared struct keeps x64's default layout under any packing")
{
    STATIC_REQUIRE(sizeof(SharedSceneDepthV1) == 112);
    STATIC_REQUIRE(offsetof(SharedSceneDepthV1, size) == 4);
    STATIC_REQUIRE(offsetof(SharedSceneDepthV1, lock) == 8);
    STATIC_REQUIRE(offsetof(SharedSceneDepthV1, submitDepth) == 16);
    STATIC_REQUIRE(offsetof(SharedSceneDepthV1, frame) == 24);
    STATIC_REQUIRE(offsetof(SharedSceneDepthV1, participants) == 32);
    STATIC_REQUIRE(offsetof(SharedSceneDepthV1, copy) == 40);
    STATIC_REQUIRE(offsetof(SharedSceneDepthV1, copyWidth) == 64);
    STATIC_REQUIRE(offsetof(SharedSceneDepthV1, copiedFrame) == 72);
    STATIC_REQUIRE(offsetof(SharedSceneDepthV1, copiedViewport) == 80);
    STATIC_REQUIRE(offsetof(SharedSceneDepthV1, copiedBy) == 104);
}
