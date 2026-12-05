#include "singularity/components/material.h"

#include <atomic>

#include <singularity/graphics/mesh_data.h>

namespace Singularity
{
    namespace Components
    {
        namespace
        {
            std::atomic<uint32_t> s_nextMaterialId{1};
        }

        Material::Material()
        {
            m_id = s_nextMaterialId.fetch_add(1, std::memory_order_relaxed);
        }

        Material::~Material() = default;

        uint32_t Material::GetId() const
        {
            return m_id;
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
    }
}