// Pixel shader shared by every pipeline, switched per draw by the shade mode in Model.params.x.
//
// Distance field (0) - text, and lines and fills through the atlas's solid block: the sampled distance to the glyph's
// outline is converted from atlas texels to screen pixels through the uv derivatives, and the pixel is covered by however
// much of it lies inside - one pixel of antialiasing at any size, distance or angle. Solid geometry samples far inside a
// shape, so it comes out opaque. The distance encoding is the font atlas's, from core/render/SdfEncoding.h.
//
// Image (1, or 2 for a view that decodes sRGB): the sample is the colour, times the tint. The target is not sRGB-encoded,
// so a view that linearized its sample is encoded back, or the image would come out darker than the file.
//
// Both results are computed and one selected, rather than branched between, so the derivatives the distance field takes
// never sit inside flow control.

#include "core/render/SdfEncoding.h"

static const float SDF_ON_EDGE = F4CF_SDF_ON_EDGE;
static const float SDF_DISTANCE_SCALE = F4CF_SDF_ON_EDGE / F4CF_SDF_SPREAD_TEXELS;

Texture2D shaderTexture : register(t0);
SamplerState textureSampler : register(s0);

cbuffer Model : register(b1) {
    row_major float4x4 matModel;
    float4 params;
};

struct PS_INPUT {
    float4 pos : SV_POSITION;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
};

float3 linearToSrgb(float3 value) {
    value = saturate(value);
    return value <= 0.0031308 ? value * 12.92 : 1.055 * pow(max(value, 1.0e-6), 1.0 / 2.4) - 0.055;
}

float4 main(PS_INPUT input) : SV_Target {
    float4 texel = shaderTexture.Sample(textureSampler, input.uv);

    float textureWidth;
    float textureHeight;
    shaderTexture.GetDimensions(textureWidth, textureHeight);
    float2 texelsAlongX = ddx(input.uv) * float2(textureWidth, textureHeight);
    float2 texelsAlongY = ddy(input.uv) * float2(textureWidth, textureHeight);
    float texelsPerPixel = sqrt(0.5 * (dot(texelsAlongX, texelsAlongX) + dot(texelsAlongY, texelsAlongY)));

    float texelsInside = (texel.r * 255.0 - SDF_ON_EDGE) / SDF_DISTANCE_SCALE;
    float coverage = saturate(texelsInside / max(texelsPerPixel, 1.0e-4) + 0.5);
    float4 glyph = float4(input.color.rgb, input.color.a * coverage);

    float3 imageRgb = params.x > 1.5 ? linearToSrgb(texel.rgb) : texel.rgb;
    float4 image = float4(imageRgb, texel.a) * input.color;

    return params.x > 0.5 ? image : glyph;
}
