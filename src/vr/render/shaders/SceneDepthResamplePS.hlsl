// Each output pixel takes the engine depth at the matching point of the world's viewport. Load rather than Sample: depth
// must not be filtered, since an average of a near and a far surface is a surface that does not exist.

Texture2D<float> engineDepth : register(t0);

cbuffer Resample : register(b0)
{
    float2 scale;
    float2 offset;
    float2 lastTexel;
    float2 padding;
};

float main(float4 position : SV_Position) : SV_Depth
{
    float2 texel = min(position.xy * scale + offset, lastTexel);
    return engineDepth.Load(int3(texel, 0));
}
