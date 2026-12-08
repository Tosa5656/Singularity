#pragma once

#include <singularitylib_export.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "property.h"
#include "type_id.h"

namespace Singularity
{
    namespace Components
    {
        class Component;
    }

    namespace Reflection
    {
        enum class TypeFlags : uint32_t
        {
            None = 0,
            Abstract = 1 << 0,
            Singleton = 1 << 1,
            Hidden = 1 << 2
        };

        constexpr TypeFlags operator|(TypeFlags left, TypeFlags right)
        {
            return static_cast<TypeFlags>(
                static_cast<uint32_t>(left) | static_cast<uint32_t>(right));
        }

        constexpr bool HasFlag(TypeFlags value, TypeFlags flag)
        {
            return (static_cast<uint32_t>(value) & static_cast<uint32_t>(flag)) != 0;
        }

        struct SINGULARITY_EXPORT TypeInfo
        {
            TypeId id = kInvalidTypeId;
            const char* name = nullptr;
            uint32_t size = 0;
            uint32_t alignment = 1;
            TypeId baseType = kInvalidTypeId;
            TypeFlags flags = TypeFlags::None;
            std::vector<Property> properties;
            std::unique_ptr<Components::Component> (*create)() = nullptr;

            [[nodiscard]] const Property* FindProperty(std::string_view name) const;
            void ForEachProperty(const std::function<void(const Property&)>& function) const;
        };

        class SINGULARITY_EXPORT TypeRegistry
        {
        public:
            static TypeRegistry& Get();

            const TypeInfo* Register(TypeInfo info);

            [[nodiscard]] const TypeInfo* Find(TypeId id) const;
            [[nodiscard]] const TypeInfo* Find(std::string_view name) const;

            [[nodiscard]] const std::vector<const TypeInfo*>& GetAll() const;
            [[nodiscard]] const std::vector<std::string>& GetErrors() const;

            void Dump() const;

        private:
            TypeRegistry() = default;

            std::unordered_map<TypeId, std::unique_ptr<TypeInfo>> m_types;
            std::unordered_map<std::string, TypeId> m_names;
            std::vector<const TypeInfo*> m_list;
            std::vector<std::string> m_errors;
        };
    }
}