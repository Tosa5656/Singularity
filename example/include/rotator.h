#pragma once

#include <glm/glm.hpp>

#include <singularity/components/component.h>
#include <singularity/components/transform.h>
#include <singularity/reflection/registration.h>
#include <singularity/scene/gameobject.h>

using namespace Singularity;

class Rotator final : public Components::Component
{
public:
    explicit Rotator(float degreesPerSecond = 0.0f)
        : m_degreesPerSecond(degreesPerSecond) {}

    void Update(float deltaTime) override
    {
        GetGameObject()->GetTransform()->RotateEuler(
            glm::vec3(0.0f, m_degreesPerSecond * deltaTime, 0.0f));
    }

    void Serialize(Serialization::Json& json) const override
    {
        json["degreesPerSecond"] = m_degreesPerSecond;
    }

    void Deserialize(const Serialization::Json& json) override
    {
        const auto value = json.find("degreesPerSecond");
        if (value != json.end() && value->is_number())
            m_degreesPerSecond = value->get<float>();
    }

    SINGULARITY_DECLARE_COMPONENT(Rotator, "Example.Rotator")

private:
    float m_degreesPerSecond;
};