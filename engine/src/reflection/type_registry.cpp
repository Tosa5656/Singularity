#include "singularity/reflection/type_info.h"

#include <string>

#include "singularity/utils/logger.h"

namespace Singularity
{
    namespace Reflection
    {
        namespace
        {
            constexpr uint32_t kMaxInheritanceDepth = 32;
        }

        TypeRegistry& TypeRegistry::Get()
        {
            static TypeRegistry registry;
            return registry;
        }

        const TypeInfo* TypeRegistry::Register(TypeInfo info)
        {
            if (info.id == kInvalidTypeId)
                return nullptr;

            auto existing = m_types.find(info.id);
            if (existing != m_types.end())
            {
                const TypeInfo* registered = existing->second.get();
                if (info.name && registered->name &&
                    std::string_view(registered->name) != info.name)
                {
                    m_errors.push_back(std::string("TypeId collision between '") +
                                       registered->name + "' and '" + info.name + "'");
                }
                return registered;
            }

            auto owned = std::make_unique<TypeInfo>(std::move(info));
            const TypeInfo* registered = owned.get();

            m_types.emplace(registered->id, std::move(owned));
            m_list.push_back(registered);

            if (registered->name)
            {
                auto [nameIt, inserted] = m_names.emplace(registered->name, registered->id);
                if (!inserted && nameIt->second != registered->id)
                {
                    m_errors.push_back(std::string("Duplicate type name '") +
                                       registered->name + "'");
                }
            }

            return registered;
        }

        const TypeInfo* TypeRegistry::Find(TypeId id) const
        {
            auto it = m_types.find(id);
            return it != m_types.end() ? it->second.get() : nullptr;
        }

        const TypeInfo* TypeRegistry::Find(std::string_view name) const
        {
            auto it = m_names.find(std::string(name));
            return it != m_names.end() ? Find(it->second) : nullptr;
        }

        const std::vector<const TypeInfo*>& TypeRegistry::GetAll() const
        {
            return m_list;
        }

        const std::vector<std::string>& TypeRegistry::GetErrors() const
        {
            return m_errors;
        }

        void TypeRegistry::Dump() const
        {
            std::string output = "Registered types: " + std::to_string(m_list.size());

            for (const TypeInfo* info : m_list)
            {
                output += "\n  ";
                output += info->name ? info->name : "<unnamed>";
                output += " (id=" + std::to_string(info->id) +
                          ", size=" + std::to_string(info->size) +
                          ", align=" + std::to_string(info->alignment);

                if (info->baseType != kInvalidTypeId)
                {
                    const TypeInfo* base = Find(info->baseType);
                    output += ", base=";
                    output += base && base->name ? base->name : "?";
                }

                output += ")";
                output += HasFlag(info->flags, TypeFlags::Abstract) ? " [abstract]" : "";
                output += HasFlag(info->flags, TypeFlags::Singleton) ? " [singleton]" : "";
                output += HasFlag(info->flags, TypeFlags::Hidden) ? " [hidden]" : "";
                output += info->create ? "" : " [no factory]";

                for (const Property& property : info->properties)
                {
                    output += "\n    - ";
                    output += property.name;
                    output += ": ";
                    output += PropertyTypeName(property.type);
                    output += " @" + std::to_string(property.offset) +
                              " (" + std::to_string(property.size) + " bytes)";

                    if (property.meta.displayName)
                        output += " \"" + std::string(property.meta.displayName) + "\"";
                    if (property.meta.min < property.meta.max)
                        output += " range[" + std::to_string(property.meta.min) +
                                  ".." + std::to_string(property.meta.max) + "]";
                    if (HasFlag(property.meta.flags, PropertyFlags::Hidden))
                        output += " [hidden]";
                }
            }

            for (const std::string& error : m_errors)
                output += "\n  ERROR: " + error;

            Utils::Logger::LogInfo("Reflection", output);
        }

        void TypeInfo::ForEachProperty(const std::function<void(const Property&)>& function) const
        {
            std::vector<const TypeInfo*> chain;
            const TypeInfo* current = this;

            for (uint32_t depth = 0; current && depth < kMaxInheritanceDepth; ++depth)
            {
                chain.push_back(current);
                current = current->baseType != kInvalidTypeId
                    ? TypeRegistry::Get().Find(current->baseType)
                    : nullptr;
            }

            for (auto it = chain.rbegin(); it != chain.rend(); ++it)
            {
                for (const Property& property : (*it)->properties)
                    function(property);
            }
        }

        const Property* TypeInfo::FindProperty(std::string_view name) const
        {
            const Property* found = nullptr;

            ForEachProperty([&](const Property& property)
            {
                if (!found && name == property.name)
                    found = &property;
            });

            return found;
        }
    }
}