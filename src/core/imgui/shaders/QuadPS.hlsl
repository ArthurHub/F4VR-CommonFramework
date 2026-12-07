// The canvases' composite: each quad samples its canvas's spot in the atlas.

Texture2D atlas : register(t0);
SamplerState atlasSampler : register(s0);

struct PS_INPUT {
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

float4 main(PS_INPUT input) : SV_Target {
    return atlas.Sample(atlasSampler, input.uv);
}
