// An image of the content whose view decodes sRGB, drawn by ImGui's backend with this in place of its own pixel shader,
// which it matches but for the encoding. The canvas texture is not sRGB-encoded, so the sample is encoded back, or the
// image would come out darker than its file.

Texture2D image : register(t0);
SamplerState imageSampler : register(s0);

struct PS_INPUT {
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
    float2 uv : TEXCOORD0;
};

float3 linearToSrgb(float3 value) {
    value = saturate(value);
    return value <= 0.0031308 ? value * 12.92 : 1.055 * pow(max(value, 1.0e-6), 1.0 / 2.4) - 0.055;
}

float4 main(PS_INPUT input) : SV_Target {
    float4 texel = image.Sample(imageSampler, input.uv);
    return input.col * float4(linearToSrgb(texel.rgb), texel.a);
}
