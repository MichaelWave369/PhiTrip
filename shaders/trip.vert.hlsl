struct Output { float4 position : SV_Position; };
Output main(uint id : SV_VertexID) {
    Output o;
    float2 p = float2((id << 1) & 2, id & 2);
    o.position = float4(p * 2.0 - 1.0, 0.0, 1.0);
    return o;
}
