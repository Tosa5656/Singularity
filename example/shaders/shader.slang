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

struct UniformBuffer
{
    float4x4 model;
    float4x4 view;
    float4x4 projection;
};
ConstantBuffer<UniformBuffer> ubo;

[shader("vertex")]
VSOutput vertMain(VSInput vertex)
{
    VSOutput output;
    output.position = mul(ubo.projection, mul(ubo.view, mul(ubo.model, float4(vertex.position, 1.0))));
    output.color = vertex.color;
    return output;
}

[shader("fragment")]
float4 fragMain(VSOutput vertex) : SV_TARGET
{
    return float4(vertex.color, 1.0);
}