// One triangle that covers the whole target, from the vertex id alone, so the pass needs no vertex buffer or input
// layout: (-1,1), (3,1), (-1,-3) in clip space.

float4 main(uint id : SV_VertexID) : SV_Position
{
    float2 corner = float2((id << 1) & 2, id & 2);
    return float4(corner * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}
