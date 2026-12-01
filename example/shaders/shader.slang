struct VSInput
{
    float3 position;
    float3 color;
    float2 uv;
};

struct VSOutput
{
    float4 position : SV_Position;
    float3 color;
    float2 uv;
};

struct UniformBuffer
{
    float4x4 model;
    float4x4 view;
    float4x4 projection;
};
ConstantBuffer<UniformBuffer> ubo;

[[vk::binding(1, 0)]]
Sampler2D uTexture;

[shader("vertex")]
VSOutput vertMain(VSInput vertex)
{
    VSOutput output;
    output.position = mul(ubo.projection, mul(ubo.view, mul(ubo.model, float4(vertex.position, 1.0))));
    output.color = vertex.color;
    output.uv = vertex.uv;
    return output;
}

[shader("fragment")]
float4 fragMain(VSOutput vertex) : SV_TARGET
{
    float4 texel = uTexture.Sample(vertex.uv);
    return float4(vertex.color * texel.rgb, texel.a);
}
