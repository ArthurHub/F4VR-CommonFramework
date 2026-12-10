// The quads' corners arrive in the target's normalized coordinates, converted from screen pixels as they are drawn
// (toTarget), so they pass through.

struct VS_INPUT {
    float3 vPos : POS;
    float2 vUV : TEXCOORD0;
};

struct VS_OUTPUT {
    float4 vPos : SV_POSITION;
    float2 vUV : TEXCOORD0;
};

VS_OUTPUT main(VS_INPUT input) {
    VS_OUTPUT output;
    output.vPos = float4(input.vPos.xy, 0.0f, 1.0f);
    output.vUV = input.vUV;
    return output;
}
