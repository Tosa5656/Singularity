#ifdef SINGULARITY_ENABLE_DEBUG
#include "property_editor.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <type_traits>

#include "singularity/components/camera.h"
#include "singularity/components/component.h"
#include "singularity/components/meshrenderer.h"
#include "singularity/components/transform.h"
#include "singularity/reflection/type_info.h"

namespace Singularity::Detail
{
    namespace
    {
        template<typename T>
        T Read(const Components::Component& component, const Reflection::Property& property)
        {
            T value{};
            std::memcpy(&value, Reflection::GetAddress(&component, property), sizeof(value));
            return value;
        }

        bool IsProperty(const Reflection::Property& property, Reflection::TypeId typeId,
            const char* name)
        {
            const Reflection::TypeInfo* type = Reflection::TypeRegistry::Get().Find(typeId);
            return type && type->FindProperty(name) == &property;
        }

        uint32_t EnumValue(const Reflection::Property& property, uint32_t index)
        {
            if (property.meta.enumValues)
                return property.meta.enumValues[index];
            return property.type == Reflection::PropertyType::Flags ? uint32_t{1} << index : index;
        }

        bool HasEnumOptions(const Reflection::Property& property)
        {
            return property.meta.enumNames && property.meta.enumCount > 0 &&
                (property.meta.enumValues
                    ? property.meta.enumValueCount == property.meta.enumCount
                    : property.type != Reflection::PropertyType::Flags || property.meta.enumCount <= 32);
        }

        void DrawSearch(ImGuiTextFilter& filter)
        {
            if (ImGui::IsWindowAppearing())
            {
                filter.Clear();
                ImGui::SetKeyboardFocusHere();
            }
            filter.Draw("Search", ImGui::GetContentRegionAvail().x);
        }

        template<typename T>
        T Bound(double value)
        {
            return static_cast<T>(std::clamp(value,
                static_cast<double>(std::numeric_limits<T>::lowest()),
                static_cast<double>(std::numeric_limits<T>::max())));
        }

        template<typename T>
        bool DrawScalar(const Reflection::Property& property, ImGuiDataType type, T& value)
        {
            const bool bounded = std::isfinite(property.meta.min) && std::isfinite(property.meta.max) &&
                property.meta.min < property.meta.max;
            const T minimum = bounded ? Bound<T>(property.meta.min) : T{};
            const T maximum = bounded ? Bound<T>(property.meta.max) : T{};
            const float speed = std::isfinite(property.meta.step) && property.meta.step > 0.0
                ? static_cast<float>(property.meta.step) : (std::is_integral_v<T> ? 1.0f : 0.01f);
            return ImGui::DragScalar("##value", type, &value, speed,
                bounded ? &minimum : nullptr, bounded ? &maximum : nullptr, nullptr,
                bounded ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None);
        }

        bool DrawVector(const Reflection::Property& property, float* values, int count)
        {
            const bool bounded = std::isfinite(property.meta.min) && std::isfinite(property.meta.max) &&
                property.meta.min < property.meta.max;
            const float minimum = bounded ? Bound<float>(property.meta.min) : 0.0f;
            const float maximum = bounded ? Bound<float>(property.meta.max) : 0.0f;
            const float speed = std::isfinite(property.meta.step) && property.meta.step > 0.0
                ? static_cast<float>(property.meta.step) : 0.01f;
            return ImGui::DragScalarN("##value", ImGuiDataType_Float, values, count, speed,
                bounded ? &minimum : nullptr, bounded ? &maximum : nullptr, nullptr,
                bounded ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None);
        }

        bool DrawEnum(const Reflection::Property& property, uint32_t& value, ImGuiTextFilter& filter)
        {
            if (!HasEnumOptions(property))
                return ImGui::InputScalar("##value", ImGuiDataType_U32, &value);

            std::string preview = std::to_string(value);
            for (uint32_t i = 0; i < property.meta.enumCount; ++i)
            {
                if (EnumValue(property, i) == value && property.meta.enumNames[i])
                    preview = property.meta.enumNames[i];
            }

            bool changed = false;
            if (ImGui::BeginCombo("##value", preview.c_str()))
            {
                DrawSearch(filter);
                for (uint32_t i = 0; i < property.meta.enumCount; ++i)
                {
                    const char* name = property.meta.enumNames[i];
                    if (!name || !filter.PassFilter(name))
                        continue;
                    ImGui::PushID(static_cast<int>(i));
                    if (ImGui::Selectable(name, value == EnumValue(property, i)))
                    {
                        value = EnumValue(property, i);
                        changed = true;
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            return changed;
        }

        bool DrawFlags(const Reflection::Property& property, uint32_t& value, ImGuiTextFilter& filter)
        {
            if (!HasEnumOptions(property))
                return ImGui::InputScalar("##value", ImGuiDataType_U32, &value, nullptr, nullptr, "%08X");

            std::string preview;
            uint32_t knownBits = 0;
            for (uint32_t i = 0; i < property.meta.enumCount; ++i)
            {
                const uint32_t mask = EnumValue(property, i);
                knownBits |= mask;
                if (mask != 0 && (value & mask) == mask && property.meta.enumNames[i])
                {
                    if (!preview.empty()) preview += " | ";
                    preview += property.meta.enumNames[i];
                }
            }
            if ((value & ~knownBits) != 0)
            {
                if (!preview.empty()) preview += " | ";
                preview += std::to_string(value & ~knownBits);
            }
            if (preview.empty()) preview = "None";

            bool changed = false;
            if (ImGui::BeginCombo("##value", preview.c_str()))
            {
                DrawSearch(filter);
                if (ImGui::Selectable("Clear all", value == 0, ImGuiSelectableFlags_NoAutoClosePopups))
                {
                    value = 0;
                    changed = true;
                }
                for (uint32_t i = 0; i < property.meta.enumCount; ++i)
                {
                    const char* name = property.meta.enumNames[i];
                    if (!name || !filter.PassFilter(name))
                        continue;
                    const uint32_t mask = EnumValue(property, i);
                    bool selected = mask == 0 ? value == 0 : (value & mask) == mask;
                    ImGui::PushID(static_cast<int>(i));
                    if (ImGui::Checkbox(name, &selected))
                    {
                        value = mask == 0 ? 0 : (selected ? value | mask : value & ~mask);
                        changed = true;
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            return changed;
        }

        bool DrawAsset(AssetId& value, ImGuiTextFilter& filter, const std::vector<Debug::AssetOption>& assets)
        {
            std::string preview = value == kInvalidAssetId ? "None" : std::to_string(value);
            for (const auto& asset : assets)
            {
                if (asset.id == value)
                    preview = asset.name + " (" + std::to_string(asset.id) + ")";
            }

            bool changed = false;
            if (ImGui::BeginCombo("##value", preview.c_str()))
            {
                DrawSearch(filter);
                if (ImGui::Selectable("None", value == kInvalidAssetId))
                {
                    value = kInvalidAssetId;
                    changed = true;
                }
                for (const auto& asset : assets)
                {
                    const std::string label = asset.name + " (" + std::to_string(asset.id) + ")";
                    if (asset.id == kInvalidAssetId || !filter.PassFilter(label.c_str()))
                        continue;
                    const std::string id = std::to_string(asset.id);
                    ImGui::PushID(id.c_str());
                    if (ImGui::Selectable(label.c_str(), value == asset.id))
                    {
                        value = asset.id;
                        changed = true;
                    }
                    ImGui::PopID();
                }
                ImGui::Separator();
                if (ImGui::InputScalar("Asset ID", ImGuiDataType_U64, &value,
                    nullptr, nullptr, nullptr, ImGuiInputTextFlags_EnterReturnsTrue))
                    changed = true;
                ImGui::EndCombo();
            }
            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("Singularity.AssetId"))
                {
                    if (payload->DataSize == sizeof(AssetId))
                    {
                        std::memcpy(&value, payload->Data, sizeof(value));
                        changed = true;
                    }
                }
                ImGui::EndDragDropTarget();
            }
            return changed;
        }
    }

    std::optional<PropertyValue> ReadProperty(const Components::Component& component,
        const Reflection::Property& property)
    {
        if (property.size != Reflection::PropertyTypeSize(property.type))
            return std::nullopt;

        switch (property.type)
        {
            case Reflection::PropertyType::Bool: return Read<bool>(component, property);
            case Reflection::PropertyType::Int32: return Read<int32_t>(component, property);
            case Reflection::PropertyType::UInt32:
            case Reflection::PropertyType::Enum:
            case Reflection::PropertyType::Flags: return Read<uint32_t>(component, property);
            case Reflection::PropertyType::Float: return Read<float>(component, property);
            case Reflection::PropertyType::Vec2: return Read<glm::vec2>(component, property);
            case Reflection::PropertyType::Vec3: return Read<glm::vec3>(component, property);
            case Reflection::PropertyType::Vec4: return Read<glm::vec4>(component, property);
            case Reflection::PropertyType::Quat: return Read<glm::quat>(component, property);
            case Reflection::PropertyType::String: return Reflection::Get<std::string>(&component, property);
            case Reflection::PropertyType::Asset: return Read<AssetId>(component, property);
        }
        return std::nullopt;
    }

    bool WriteProperty(Components::Component& component, const Reflection::Property& property,
        const PropertyValue& value)
    {
        if (Reflection::HasFlag(property.meta.flags, Reflection::PropertyFlags::ReadOnly))
            return false;

        const auto current = ReadProperty(component, property);
        if (!current || current->index() != value.index())
            return false;

        if (IsProperty(property, Components::Component::kTypeId, "enabled"))
        {
            component.SetEnabled(std::get<bool>(value));
            return true;
        }
        if (auto* transform = dynamic_cast<Components::Transform*>(&component))
        {
            if (IsProperty(property, Components::Transform::kTypeId, "localPosition"))
            {
                transform->SetLocalPosition(std::get<glm::vec3>(value));
                return true;
            }
            if (IsProperty(property, Components::Transform::kTypeId, "localScale"))
            {
                transform->SetLocalScale(std::get<glm::vec3>(value));
                return true;
            }
            if (IsProperty(property, Components::Transform::kTypeId, "localRotation"))
            {
                const glm::quat rotation = std::get<glm::quat>(value);
                const float length = glm::dot(rotation, rotation);
                if (!std::isfinite(length) || length <= 0.0f)
                    return false;
                transform->SetLocalRotation(glm::normalize(rotation));
                return true;
            }
        }
        if (auto* camera = dynamic_cast<Components::Camera*>(&component))
        {
            if (IsProperty(property, Components::Camera::kTypeId, "fov"))
            {
                camera->SetFov(std::get<float>(value));
                return true;
            }
            if (IsProperty(property, Components::Camera::kTypeId, "near"))
            {
                camera->SetNearPlane(std::get<float>(value));
                return true;
            }
            if (IsProperty(property, Components::Camera::kTypeId, "far"))
            {
                camera->SetFarPlane(std::get<float>(value));
                return true;
            }
        }
        if (auto* renderer = dynamic_cast<Components::MeshRenderer*>(&component))
        {
            if (IsProperty(property, Components::MeshRenderer::kTypeId, "mesh"))
            {
                renderer->SetMeshAsset(std::get<AssetId>(value));
                return true;
            }
        }
        if (property.type == Reflection::PropertyType::String)
        {
            Reflection::Set(&component, property, std::get<std::string>(value));
            return true;
        }
        std::visit([&](const auto& data)
        {
            using T = std::decay_t<decltype(data)>;
            if constexpr (!std::is_same_v<T, std::string>)
                std::memcpy(Reflection::GetAddress(&component, property), &data, sizeof(data));
        }, value);
        return true;
    }

    bool DrawPropertyValue(const Reflection::Property& property, PropertyValue& value,
        ImGuiTextFilter& filter, const std::vector<Debug::AssetOption>& assets)
    {
        switch (property.type)
        {
            case Reflection::PropertyType::Bool:
                return ImGui::Checkbox("##value", &std::get<bool>(value));
            case Reflection::PropertyType::Float:
                return DrawScalar(property, ImGuiDataType_Float, std::get<float>(value));
            case Reflection::PropertyType::Int32:
                return DrawScalar(property, ImGuiDataType_S32, std::get<int32_t>(value));
            case Reflection::PropertyType::UInt32:
                return DrawScalar(property, ImGuiDataType_U32, std::get<uint32_t>(value));
            case Reflection::PropertyType::Vec2:
            {
                auto& vector = std::get<glm::vec2>(value);
                float data[2] = { vector.x, vector.y };
                if (!DrawVector(property, data, 2)) return false;
                vector = glm::vec2(data[0], data[1]);
                return true;
            }
            case Reflection::PropertyType::Vec3:
            {
                auto& vector = std::get<glm::vec3>(value);
                float data[3] = { vector.x, vector.y, vector.z };
                const bool changed = Reflection::HasFlag(property.meta.flags, Reflection::PropertyFlags::Color)
                    ? ImGui::ColorEdit3("##value", data) : DrawVector(property, data, 3);
                if (!changed) return false;
                vector = glm::vec3(data[0], data[1], data[2]);
                return true;
            }
            case Reflection::PropertyType::Vec4:
            {
                auto& vector = std::get<glm::vec4>(value);
                float data[4] = { vector.x, vector.y, vector.z, vector.w };
                const bool changed = Reflection::HasFlag(property.meta.flags, Reflection::PropertyFlags::Color)
                    ? ImGui::ColorEdit4("##value", data) : DrawVector(property, data, 4);
                if (!changed) return false;
                vector = glm::vec4(data[0], data[1], data[2], data[3]);
                return true;
            }
            case Reflection::PropertyType::Quat:
            {
                auto& rotation = std::get<glm::quat>(value);
                float data[4] = { rotation.x, rotation.y, rotation.z, rotation.w };
                if (!DrawVector(property, data, 4)) return false;
                const glm::quat edited(data[3], data[0], data[1], data[2]);
                const float length = glm::dot(edited, edited);
                if (!std::isfinite(length) || length <= 0.0f) return false;
                rotation = glm::normalize(edited);
                return true;
            }
            case Reflection::PropertyType::Enum:
                return DrawEnum(property, std::get<uint32_t>(value), filter);
            case Reflection::PropertyType::Flags:
                return DrawFlags(property, std::get<uint32_t>(value), filter);
            case Reflection::PropertyType::Asset:
                return DrawAsset(std::get<AssetId>(value), filter, assets);
            case Reflection::PropertyType::String:
            {
                auto& text = std::get<std::string>(value);
                std::vector<char> buffer(text.size() + 256, '\0');
                std::memcpy(buffer.data(), text.data(), text.size());
                if (!ImGui::InputText("##value", buffer.data(), buffer.size())) return false;
                text = buffer.data();
                return true;
            }
        }
        return false;
    }
}
#endif

