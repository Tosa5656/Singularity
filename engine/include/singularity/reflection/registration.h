#pragma once

#ifndef SINGULARITY_REFLECTION_REGISTRATION_H
#define SINGULARITY_REFLECTION_REGISTRATION_H

#include <memory>
#include <type_traits>

#include "property.h"
#include "type_id.h"
#include "type_info.h"

namespace Singularity
{
    namespace Reflection
    {
        template<typename T>
        struct ComponentRegistrar
        {
            ComponentRegistrar(const char* name,
                               TypeId id,
                               uint32_t size,
                               uint32_t alignment,
                               TypeId baseType,
                               TypeFlags flags,
                               std::unique_ptr<Components::Component> (*factory)())
            {
                TypeInfo info;
                info.id = id;
                info.name = name;
                info.size = size;
                info.alignment = alignment;
                info.baseType = baseType;
                info.flags = flags;
                info.create = HasFlag(flags, TypeFlags::Abstract) ? nullptr : factory;

                T::RegisterProperties(info);

                TypeRegistry::Get().Register(std::move(info));
            }
        };
    }
}

#define SINGULARITY_DETAIL_CAT_IMPL(left, right) left##right
#define SINGULARITY_DETAIL_CAT(left, right) SINGULARITY_DETAIL_CAT_IMPL(left, right)

#define SINGULARITY_DECLARE_COMPONENT(Type, NameLiteral)                                  \
public:                                                                                   \
    static constexpr const char* kTypeName = NameLiteral;                                 \
    static constexpr ::Singularity::Reflection::TypeId kTypeId =                          \
        ::Singularity::Reflection::HashTypeName(NameLiteral);                             \
    static void RegisterProperties(::Singularity::Reflection::TypeInfo& info);            \
    [[nodiscard]] ::Singularity::Reflection::TypeId GetTypeId() const override            \
    {                                                                                     \
        return kTypeId;                                                                   \
    }                                                                                     \
    [[nodiscard]] const char* GetTypeName() const override                                \
    {                                                                                     \
        return kTypeName;                                                                 \
    }

#define SINGULARITY_REGISTER_COMPONENT(Type, Base, Flags)                                 \
    SINGULARITY_REGISTER_COMPONENT_IMPL(Type, Base::kTypeId, Flags)

#define SINGULARITY_REGISTER_ROOT_COMPONENT(Type, Flags)                                  \
    SINGULARITY_REGISTER_COMPONENT_IMPL(Type, ::Singularity::Reflection::kInvalidTypeId, Flags)

#define SINGULARITY_REGISTER_COMPONENT_IMPL(Type, BaseTypeId, Flags)                      \
    namespace                                                                             \
    {                                                                                     \
        const ::Singularity::Reflection::ComponentRegistrar<Type>                         \
            SINGULARITY_DETAIL_CAT(s_singularity_component_registrar_, __LINE__){          \
                Type::kTypeName,                                                          \
                Type::kTypeId,                                                            \
                static_cast<uint32_t>(sizeof(Type)),                                      \
                static_cast<uint32_t>(alignof(Type)),                                     \
                BaseTypeId,                                                               \
                Flags,                                                                    \
                +[]() -> std::unique_ptr<::Singularity::Components::Component>            \
                {                                                                         \
                    return std::make_unique<Type>();                                      \
                }                                                                         \
            };                                                                            \
    }                                                                                     \
    void Type::RegisterProperties(::Singularity::Reflection::TypeInfo& info)

#define SINGULARITY_PROPERTY(Class, Member, Name, Kind, ...)                              \
    info.properties.push_back(                                                            \
        [&]() -> ::Singularity::Reflection::Property                                      \
        {                                                                                 \
            using SingularityPropertyMemberType =                                         \
                std::remove_cvref_t<decltype(Class::Member)>;                             \
            static_assert(::Singularity::Reflection::PropertyTypeSize(                    \
                              ::Singularity::Reflection::PropertyType::Kind) ==           \
                              sizeof(SingularityPropertyMemberType),                      \
                          "SINGULARITY_PROPERTY: Kind does not match the member type");    \
            return ::Singularity::Reflection::MakeProperty<Class>(                        \
                Name,                                                                     \
                ::Singularity::Reflection::PropertyType::Kind,                            \
                &Class::Member,                                                           \
                ::Singularity::Reflection::MakeMeta(__VA_ARGS__));                        \
        }())
#endif