struct VSInput
{
    float3 position;
    float3 color;
};

struct VSOutput
{
    float4 position : SV_Position;
    float3 color;
};

[shader("vertex")]
VSOutput vertMain(VSInput vertex)
{
    VSOutput output;
    output.position = float4(vertex.position, 1.0);
    output.color = vertex.color;
    return output;
}

[shader("fragment")]
float4 fragMain(VSOutput vertex) : SV_TARGET
{
    return float4(vertex.color, 1.0);
}