#ifndef F4CF_RENDER_SDF_ENCODING_H
#define F4CF_RENDER_SDF_ENCODING_H

// How a distance-field texel encodes distance, in macros plain enough for both C++ (TextFont.h) and the overlay's pixel
// shader (vr/render/shaders/PrimitiveDrawPS.hlsl), which includes this file as it is compiled at build time: the byte is
// F4CF_SDF_ON_EDGE exactly on a glyph's outline, and saturates F4CF_SDF_SPREAD_TEXELS from the edge. No #pragma once,
// which the shader compiler warns of.
#define F4CF_SDF_ON_EDGE 128.0f
#define F4CF_SDF_SPREAD_TEXELS 8

#endif
