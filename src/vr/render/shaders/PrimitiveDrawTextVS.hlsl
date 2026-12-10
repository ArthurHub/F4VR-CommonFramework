// Screen-space text vertex shader: quads already in clip space. ROCK DebugBodyOverlay.cpp:282-303.

struct VS_INPUT {
    float3 vPos : POS;
    float2 vUV : TEXCOORD0;
    float4 vColor : COLOR0;
};

struct VS_OUTPUT {
    float4 vPos : SV_POSITION;
    float4 vColor : COLOR0;
    float2 vUV : TEXCOORD0;
};

VS_OUTPUT main(VS_INPUT input) {
    VS_OUTPUT output;
    output.vPos = float4(input.vPos.xy, 0.0f, 1.0f);
    output.vColor = input.vColor;
    output.vUV = input.vUV;
    return output;
}
