#include "singularity/components/light.h"

#include <algorithm>

#include <singularity/components/transform.h>
#include <singularity/scene/gameobject.h>

namespace Singularity
{
    namespace Components
    {
        void Light::SetType(LightType type)
        {
            m_type = type;
        }

        LightType Light::GetType() const
        {
            return m_type;
        }

        void Light::SetPosition(const glm::vec3& position)
        {
            if (!m_gameObject) return;

            Transform* transform = m_gameObject->GetTransform();
            if (transform) transform->SetWorldPosition(position);
        }

        glm::vec3 Light::GetPosition() const
        {
            if (m_gameObject)
            {
                const Transform* transform = m_gameObject->GetTransform();
                if (transform) return transform->GetWorldPosition();
            }

            return glm::vec3(5.0f);
        }

        void Light::SetDirection(const glm::vec3& direction)
        {
            if (glm::length(direction) < 0.0001f) return;
            if (!m_gameObject) return;

            Transform* transform = m_gameObject->GetTransform();
            if (!transform) return;

            transform->LookAt(transform->GetWorldPosition() + glm::normalize(direction));
        }

        glm::vec3 Light::GetDirection() const
        {
            if (m_gameObject)
            {
                const Transform* transform = m_gameObject->GetTransform();
                if (transform) return transform->GetForward();
            }

            return glm::vec3(0.0f, -1.0f, 0.0f);
        }

        void Light::SetColor(const glm::vec3& color)
        {
            m_color = color;
        }

        void Light::SetIntensity(float intensity)
        {
            m_intensity = intensity;
        }

        glm::vec3 Light::GetColor() const
        {
            return m_color;
        }

        float Light::GetIntensity() const
        {
            return m_intensity;
        }

        void Light::SetAmbient(const glm::vec3& ambient)
        {
            m_ambient = ambient;
        }

        glm::vec3 Light::GetAmbient() const
        {
            return m_ambient;
        }

        void Light::SetAttenuation(const glm::vec3& attenuation)
        {
            m_attenuation = attenuation;
        }

        const glm::vec3& Light::GetAttenuation() const
        {
            return m_attenuation;
        }

        void Light::SetSpotAngles(float innerDegrees, float outerDegrees)
        {
            const float inner = std::clamp(innerDegrees, 0.0f, 90.0f);
            const float outer = std::clamp(outerDegrees, 0.0f, inner);

            m_cosInnerCutoff = glm::cos(glm::radians(inner));
            m_cosOuterCutoff = glm::cos(glm::radians(outer));
        }

        float Light::GetCosInnerCutoff() const
        {
            return m_cosInnerCutoff;
        }

        float Light::GetCosOuterCutoff() const
        {
            return m_cosOuterCutoff;
        }

        LightData Light::GetLightData() const
        {
            LightData data;
            data.type = m_type;
            data.color = glm::vec4(m_color * m_intensity, 1.0f);
            data.ambient = glm::vec4(m_ambient, 1.0f);
            data.attenuation = m_attenuation;
            data.cosInnerCutoff = m_cosInnerCutoff;
            data.cosOuterCutoff = m_cosOuterCutoff;

            if (m_gameObject)
            {
                const Transform* transform = m_gameObject->GetTransform();
                if (transform)
                {
                    data.position = glm::vec4(transform->GetWorldPosition(), 1.0f);
                    data.direction = glm::vec4(transform->GetForward(), 0.0f);
                }
            }

            return data;
        }

        namespace
        {
            constexpr const char* kLightTypeNames[] = { "Directional", "Point", "Spot" };
        }

        SINGULARITY_REGISTER_COMPONENT(Light, Component, Reflection::TypeFlags::None)
        {
            using namespace Reflection;

            SINGULARITY_PROPERTY(Light, m_type, "type", Enum,
                DisplayName("Type"), EnumNames(kLightTypeNames),
                Tooltip("Type of the light source"));
            SINGULARITY_PROPERTY(Light, m_color, "color", Vec3,
                DisplayName("Color"), ColorFlag(),
                Tooltip("RGB color of the emitted light"));
            SINGULARITY_PROPERTY(Light, m_intensity, "intensity", Float,
                DisplayName("Intensity"), Range(0.0, 100.0, 0.05),
                Tooltip("Brightness multiplier of the light source"));
            SINGULARITY_PROPERTY(Light, m_ambient, "ambient", Vec3,
                DisplayName("Ambient"),
                Tooltip("Ambient light contribution color"));
            SINGULARITY_PROPERTY(Light, m_attenuation, "attenuation", Vec3,
                DisplayName("Attenuation"),
                Tooltip("Constant, linear and quadratic attenuation factors"));
            SINGULARITY_PROPERTY(Light, m_cosInnerCutoff, "cosInnerCutoff", Float,
                DisplayName("Inner Cutoff"), Range(0.0, 1.0),
                Tooltip("Cosine of the inner spot cone angle"));
            SINGULARITY_PROPERTY(Light, m_cosOuterCutoff, "cosOuterCutoff", Float,
                DisplayName("Outer Cutoff"), Range(0.0, 1.0),
                Tooltip("Cosine of the outer spot cone angle"));
        }
    }
}