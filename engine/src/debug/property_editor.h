#pragma once

#include <optional>
#include <variant>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <imgui.h>

#include "singularity/debug/debug.h"
#include "singularity/reflection/property.h"

namespace Singularity::Detail
{
    using PropertyValue = std::variant<bool, int32_t, uint32_t, float,
        glm::vec2, glm::vec3, glm::vec4, glm::quat, std::string, AssetId>;

    std::optional<PropertyValue> ReadProperty(const Components::Component& component,
        const Reflection::Property& property);
    bool WriteProperty(Components::Component& component,
        const Reflection::Property& property, const PropertyValue& value);
    bool DrawPropertyValue(const Reflection::Property& property, PropertyValue& value,
        ImGuiTextFilter& filter, const std::vector<Debug::AssetOption>& assets);
}