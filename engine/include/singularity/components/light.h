#pragma once

#include <glm/glm.hpp>

#include <singularity/graphics/light.h>
#include <singularitylib_export.h>

#include <singularity/reflection/registration.h>

#include "component.h"

namespace Singularity
{
    namespace Components
    {
        class SINGULARITY_EXPORT Light : public Component
        {
        public:
            void SetType(LightType type);
            LightType GetType() const;

            void SetPosition(const glm::vec3& position);
            glm::vec3 GetPosition() const;

            void SetDirection(const glm::vec3& direction);
            glm::vec3 GetDirection() const;

            void SetColor(const glm::vec3& color);
            void SetIntensity(float intensity);
            glm::vec3 GetColor() const;
            float GetIntensity() const;

            void SetAmbient(const glm::vec3& ambient);
            glm::vec3 GetAmbient() const;

            void SetAttenuation(const glm::vec3& attenuation);
            const glm::vec3& GetAttenuation() const;

            void SetSpotAngles(float innerDegrees, float outerDegrees);
            float GetCosInnerCutoff() const;
            float GetCosOuterCutoff() const;

            LightData GetLightData() const;

            void Serialize(Serialization::Json& json) const override;
            void Deserialize(const Serialization::Json& json) override;

            SINGULARITY_DECLARE_COMPONENT(Light, "Singularity.Components.Light")
        private:
            LightType m_type = LightType::Point;
            glm::vec3 m_color = glm::vec3(1.0f);
            float m_intensity = 1.0f;
            glm::vec3 m_ambient = glm::vec3(0.1f);
            glm::vec3 m_attenuation = glm::vec3(1.0f, 0.09f, 0.032f);
            float m_cosInnerCutoff = 0.91f;
            float m_cosOuterCutoff = 0.82f;
        };
    }
}