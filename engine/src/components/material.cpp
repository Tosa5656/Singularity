#include "singularity/components/material.h"

#include <algorithm>
#include <atomic>
#include <unordered_map>

#include <singularity/graphics/mesh_data.h>
#include <singularity/serialization/value.h>

namespace Singularity
{
    namespace Components
    {
        namespace
        {
            std::atomic<uint32_t> s_nextMaterialId{1};

            std::unordered_map<uint32_t, Material*>& MaterialRegistry()
            {
                static std::unordered_map<uint32_t, Material*> materials;
                return materials;
            }
        }

        Material::Material()
        {
            m_id = s_nextMaterialId.fetch_add(1, std::memory_order_relaxed);
            MaterialRegistry().emplace(m_id, this);
        }

        Material::~Material()
        {
            MaterialRegistry().erase(m_id);
        }

        uint32_t Material::GetId() const
        {
            return m_id;
        }

        Material* Material::FindById(uint32_t id)
        {
            auto it = MaterialRegistry().find(id);
            return it == MaterialRegistry().end() ? nullptr : it->second;
        }

        std::vector<Material*> Material::GetAll()
        {
            std::vector<Material*> materials;
            materials.reserve(MaterialRegistry().size());
            for (const auto& entry : MaterialRegistry())
            {
                if (entry.second)
                    materials.push_back(entry.second);
            }

            std::sort(materials.begin(), materials.end(),
                [](const Material* left, const Material* right)
                {
                    return left->GetId() < right->GetId();
                });
            return materials;
        }

        bool Material::IsAlive(uint32_t id)
        {
            return MaterialRegistry().find(id) != MaterialRegistry().end();
        }

        void Material::SetColor(const glm::vec4& color)
        {
            m_color = color;
        }

        const glm::vec4& Material::GetColor() const
        {
            return m_color;
        }

        void Material::SetTexturePath(const std::string& path)
        {
            m_texturePath = path;
        }

        const std::string& Material::GetTexturePath() const
        {
            return m_texturePath;
        }

        AssetId Material::GetTextureAssetId() const
        {
            return HashAssetPath(m_texturePath);
        }

        bool Material::HasTexture() const
        {
            return !m_texturePath.empty();
        }

        void Material::SetShader(const Utils::ShaderReference& shader)
        {
            m_shader = shader;
        }

        const Utils::ShaderReference& Material::GetShader() const
        {
            return m_shader;
        }

        void Material::SetShaderPack(const Utils::ShaderPackReader& shaderPack, uint32_t variantHash)
        {
            m_shader.pack = &shaderPack;
            m_shader.variantHash = variantHash;
        }

        void Material::SetShaderPack(const Utils::ShaderPackReader* shaderPack, uint32_t variantHash)
        {
            m_shader.pack = shaderPack;
            m_shader.variantHash = variantHash;
        }

        bool Material::HasCustomShader() const
        {
            return m_shader.IsValid();
        }

        void Material::SetAmbient(const glm::vec3& ambient)
        {
            m_ambient = ambient;
        }

        const glm::vec3& Material::GetAmbient() const
        {
            return m_ambient;
        }

        void Material::SetSpecular(const glm::vec3& specular)
        {
            m_specular = specular;
        }

        const glm::vec3& Material::GetSpecular() const
        {
            return m_specular;
        }

        void Material::SetShininess(float shininess)
        {
            m_shininess = shininess;
        }

        float Material::GetShininess() const
        {
            return m_shininess;
        }

        void Material::SetRenderQueue(uint32_t queue)
        {
            m_renderQueue = queue;
        }

        void Material::SetRenderQueue(RenderQueue queue)
        {
            m_renderQueue = static_cast<uint32_t>(queue);
        }

        uint32_t Material::GetRenderQueue() const
        {
            return m_renderQueue;
        }

        bool Material::IsTransparent() const
        {
            return IsTransparentQueue(m_renderQueue);
        }

        void Material::Serialize(Serialization::Json& json) const
        {
            json["color"] = Serialization::EncodeVec4(m_color);
            json["texturePath"] = m_texturePath;
            json["ambient"] = Serialization::EncodeVec3(m_ambient);
            json["specular"] = Serialization::EncodeVec3(m_specular);
            json["shininess"] = m_shininess;
            json["renderQueue"] = m_renderQueue;
        }

        void Material::Deserialize(const Serialization::Json& json)
        {
            if (const auto color = json.find("color"); color != json.end())
            {
                if (const auto value = Serialization::DecodeVec4(*color))
                    m_color = *value;
            }

            if (const auto texturePath = json.find("texturePath");
                texturePath != json.end() && texturePath->is_string())
                m_texturePath = texturePath->get<std::string>();

            if (const auto ambient = json.find("ambient"); ambient != json.end())
            {
                if (const auto value = Serialization::DecodeVec3(*ambient))
                    m_ambient = *value;
            }

            if (const auto specular = json.find("specular"); specular != json.end())
            {
                if (const auto value = Serialization::DecodeVec3(*specular))
                    m_specular = *value;
            }

            if (const auto shininess = json.find("shininess"); shininess != json.end() && shininess->is_number())
                m_shininess = shininess->get<float>();

            if (const auto renderQueue = json.find("renderQueue");
                renderQueue != json.end() && renderQueue->is_number_unsigned())
                m_renderQueue = renderQueue->get<std::uint32_t>();
        }

        SINGULARITY_REGISTER_COMPONENT(Material, Component, Reflection::TypeFlags::None)
        {
            using namespace Reflection;

            SINGULARITY_PROPERTY(Material, m_color, "color", Vec4,
                DisplayName("Color"), ColorFlag(),
                Tooltip("Base RGBA diffuse tint color"));
            SINGULARITY_PROPERTY(Material, m_texturePath, "texturePath", String,
                DisplayName("Texture"), AssetPathFlag(), AssetType("Texture"),
                Tooltip("Path to the diffuse texture asset"));
            SINGULARITY_PROPERTY(Material, m_ambient, "ambient", Vec3,
                DisplayName("Ambient"),
                Tooltip("Ambient light reflectance factor"));
            SINGULARITY_PROPERTY(Material, m_specular, "specular", Vec3,
                DisplayName("Specular"),
                Tooltip("Specular highlight color and intensity"));
            SINGULARITY_PROPERTY(Material, m_shininess, "shininess", Float,
                DisplayName("Shininess"), Range(1.0, 1024.0),
                Tooltip("Specular exponent controlling highlight sharpness"));
            SINGULARITY_PROPERTY(Material, m_renderQueue, "renderQueue", UInt32,
                DisplayName("Render Queue"), Range(0.0, 5000.0),
                Tooltip("Background 1000, Geometry 2000, AlphaTest 2450, Transparent 3000, Overlay 4000"));
        }
    }
}