#pragma once

#include <cmath>

#include <glm/glm.hpp>

#include <singularity/components/component.h>
#include <singularity/components/transform.h>
#include <singularity/reflection/registration.h>
#include <singularity/scene/gameobject.h>

using namespace Singularity;

class AudioMover final : public Components::Component
{
public:
    explicit AudioMover(float speed = 0.6f, float nearZ = 1.5f, float farZ = 5.5f)
        : m_speed(speed), m_nearZ(nearZ), m_farZ(farZ) {}

    void Update(float deltaTime) override
    {
        m_time += deltaTime * m_speed;
        const float blend = 0.5f + 0.5f * std::sin(m_time);
        glm::vec3 position = GetGameObject()->GetTransform()->GetLocalPosition();
        position.z = m_nearZ + (m_farZ - m_nearZ) * blend;
        GetGameObject()->GetTransform()->SetLocalPosition(position);
    }

    void Serialize(Serialization::Json& json) const override
    {
        json["speed"] = m_speed;
        json["nearZ"] = m_nearZ;
        json["farZ"] = m_farZ;
        json["time"] = m_time;
    }

    void Deserialize(const Serialization::Json& json) override
    {
        if (const auto speed = json.find("speed"); speed != json.end() && speed->is_number())
            m_speed = speed->get<float>();
        if (const auto nearZ = json.find("nearZ"); nearZ != json.end() && nearZ->is_number())
            m_nearZ = nearZ->get<float>();
        if (const auto farZ = json.find("farZ"); farZ != json.end() && farZ->is_number())
            m_farZ = farZ->get<float>();
        if (const auto time = json.find("time"); time != json.end() && time->is_number())
            m_time = time->get<float>();
    }

    SINGULARITY_DECLARE_COMPONENT(AudioMover, "Example.AudioMover")

private:
    float m_speed;
    float m_nearZ;
    float m_farZ;
    float m_time = 0.0f;
};