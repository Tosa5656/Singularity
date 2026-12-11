#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include <singularity/graphics/render_queue.h>
#include <singularity/graphics/shader_reference.h>
#include <singularitylib_export.h>

#include <singularity/core/id.h>
#include <singularity/reflection/registration.h>

#include "component.h"

namespace Singularity
{
    namespace Components
    {
        class SINGULARITY_EXPORT Material : public Component
        {
        public:
            Material();
            ~Material() override;

            Material(const Material&) = delete;
            Material& operator=(const Material&) = delete;

            uint32_t GetId() const;

            static Material* FindById(uint32_t id);
            static std::vector<Material*> GetAll();
            static bool IsAlive(uint32_t id);

            void SetColor(const glm::vec4& color);
            const glm::vec4& GetColor() const;

            void SetTexturePath(const std::string& path);
            const std::string& GetTexturePath() const;
            [[nodiscard]] AssetId GetTextureAssetId() const;
            bool HasTexture() const;

            void SetAmbient(const glm::vec3& ambient);
            const glm::vec3& GetAmbient() const;

            void SetSpecular(const glm::vec3& specular);
            const glm::vec3& GetSpecular() const;

            void SetShininess(float shininess);
            float GetShininess() const;

            void SetShader(const Utils::ShaderReference& shader);
            const Utils::ShaderReference& GetShader() const;
            void SetShaderPack(const Utils::ShaderPackReader& shaderPack,
                               uint32_t variantHash = 0);
            void SetShaderPack(const Utils::ShaderPackReader* shaderPack,
                               uint32_t variantHash = 0);
            bool HasCustomShader() const;

            void SetRenderQueue(uint32_t queue);
            void SetRenderQueue(RenderQueue queue);
            uint32_t GetRenderQueue() const;
            bool IsTransparent() const;

            void Serialize(Serialization::Json& json) const override;
            void Deserialize(const Serialization::Json& json) override;

            SINGULARITY_DECLARE_COMPONENT(Material, "Singularity.Components.Material")
        private:
            uint32_t m_id = 0;
            glm::vec4 m_color = glm::vec4(1.0f);
            std::string m_texturePath;
            glm::vec3 m_ambient = glm::vec3(1.0f);
            glm::vec3 m_specular = glm::vec3(0.5f);
            float m_shininess = 32.0f;
            Utils::ShaderReference m_shader;
            uint32_t m_renderQueue = kGeometryQueue;
        };
    }
}