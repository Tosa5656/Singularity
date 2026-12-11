#ifndef SINGULARITY_MAX_LIGHTS
#define SINGULARITY_MAX_LIGHTS 8
#endif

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

struct LightData
{
    float4 position;
    float4 direction;
    float4 color;
    float4 ambient;
    float4 attenuation;
    float4 cutoff;
};

struct UniformBuffer
{
    float4x4 model;
    float4x4 view;
    float4x4 projection;
    float4x4 normalMatrix;
    float4 color;
    float4 viewPosition;
    float4 materialAmbient;
    float4 materialSpecular;
    LightData lights[SINGULARITY_MAX_LIGHTS];
    uint lightCount;
    uint useTexture;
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
    output.color = vertex.color * ubo.color.rgb;
    output.uv = vertex.uv;
    output.normal = mul((float3x3)ubo.normalMatrix, vertex.normal);

    return output;
}

[shader("fragment")]
float4 fragMain(VSOutput vertex) : SV_TARGET
{
    float4 texel = float4(1.0, 1.0, 1.0, 1.0);
    if (ubo.useTexture != 0)
        texel = uTexture.Sample(vertex.uv);
    float3 albedo = vertex.color * texel.rgb;

    float3 ka = ubo.materialAmbient.rgb;
    float3 ks = ubo.materialSpecular.rgb;
    float shininess = max(ubo.materialSpecular.a, 1.0);

    float3 N = vertex.normal;
    float normalLengthSquared = dot(N, N);
    N = normalLengthSquared > 1e-12 ? N * rsqrt(normalLengthSquared) : float3(0.0, 1.0, 0.0);
    float3 V = normalize(ubo.viewPosition.xyz - vertex.fragPosition);

    float3 result = float3(0.0, 0.0, 0.0);
    float3 ambient = float3(0.0, 0.0, 0.0);

    for (int i = 0; i < int(ubo.lightCount); ++i)
    {
        LightData light = ubo.lights[i];
        int type = int(light.position.w);

        float3 L;
        float attenuation = 1.0;

        if (type == 0)
        {
            L = normalize(-light.direction.xyz);
        }
        else
        {
            float3 toLight = light.position.xyz - vertex.fragPosition;
            float dist = length(toLight);
            L = toLight / max(dist, 0.0001);
            attenuation = 1.0 / max(light.attenuation.x + light.attenuation.y * dist
                + light.attenuation.z * dist * dist, 0.0001);
            attenuation = clamp(attenuation, 0.0, 1.0);
        }

        float3 R = reflect(-L, N);
        float3 diffuse = max(dot(N, L), 0.0) * light.color.rgb * albedo;
        float3 specular = pow(max(dot(R, V), 0.0), shininess) * light.color.rgb * ks;

        float spot = 1.0;
        if (type == 2)
        {
            float theta = dot(normalize(light.direction.xyz), -L);
            float inner = light.cutoff.x;
            float outer = light.cutoff.y;
            spot = clamp((theta - outer) / max(inner - outer, 0.001), 0.0, 1.0);
        }

        result += (diffuse + specular) * attenuation * spot;
        ambient += light.ambient.rgb;
    }

    result += ambient * albedo * ka;

    float alpha = clamp(ubo.color.a * texel.a, 0.0, 1.0);
    return float4(result, alpha);
}