struct VSInput
{
    float3 position;
    float3 color;
    float2 uv;
    float3 normal;
};

struct VSOutput
{
    float4 position : SV_Position;
    float3 fragPosition;
    float3 color;
    float2 uv;
    float3 normal;
};

struct UniformBuffer
{
    float4x4 model;
    float4x4 view;
    float4x4 projection;
    float4x4 normalMatrix;
    float3 lightColor;
    float3 lightPosition;
    float3 viewPosition;
};
ConstantBuffer<UniformBuffer> ubo;

[[vk::binding(1, 0)]]
Sampler2D uTexture;

[shader("vertex")]
VSOutput vertMain(VSInput vertex)
{
    VSOutput output;

    float4 worldPos = mul(ubo.model, float4(vertex.position, 1.0));

    output.position = mul(ubo.projection, mul(ubo.view, worldPos));
    output.fragPosition = worldPos.xyz;
    output.color = vertex.color;
    output.uv = vertex.uv;

    output.normal = mul((float3x3)ubo.normalMatrix, vertex.normal);

    return output;
}

[shader("fragment")]
float4 fragMain(VSOutput vertex) : SV_TARGET
{
    float ambientStrength = 0.1;
    float3 ambient = ambientStrength * ubo.lightColor;

    float3 norm = normalize(vertex.normal);
    float3 toLight = ubo.lightPosition - vertex.fragPosition;
    float3 lightDir = normalize(toLight);

    float dist = length(toLight);
    float attenuation = 1.0 / (1.0 + 0.09 * dist + 0.032 * dist * dist);

    float diff = max(dot(norm, lightDir), 0.0);
    float3 diffuse = diff * ubo.lightColor * attenuation;

    float specularStrength = 0.5;
    float shininess = 128.0;
    float3 viewDir = normalize(ubo.viewPosition - vertex.fragPosition);
    float3 halfDir = normalize(lightDir + viewDir);
    float spec = diff > 0.0 ? pow(max(dot(norm, halfDir), 0.0), shininess) : 0.0;
    float3 specular = specularStrength * spec * ubo.lightColor * attenuation;

    float4 texel = uTexture.Sample(vertex.uv);
    float3 albedo = vertex.color * texel.rgb;
    return float4((ambient + diffuse) * albedo + specular, texel.a);
}