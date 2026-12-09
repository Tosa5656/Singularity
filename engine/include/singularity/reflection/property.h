#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace Singularity
{
    namespace Reflection
    {
        enum class PropertyType : uint8_t
        {
            Bool,
            Int32,
            UInt32,
            Float,
            Vec2,
            Vec3,
            Vec4,
            Quat,
            String,
            Enum,
            Asset,
            Flags
        };

        enum class PropertyFlags : uint32_t
        {
            None = 0,
            ReadOnly = 1 << 0,
            Hidden = 1 << 1,
            Color = 1 << 2,
            AssetPath = 1 << 3
        };

        constexpr PropertyFlags operator|(PropertyFlags left, PropertyFlags right)
        {
            return static_cast<PropertyFlags>(
                static_cast<uint32_t>(left) | static_cast<uint32_t>(right));
        }

        constexpr bool HasFlag(PropertyFlags value, PropertyFlags flag)
        {
            return (static_cast<uint32_t>(value) & static_cast<uint32_t>(flag)) != 0;
        }

        constexpr uint32_t PropertyTypeSize(PropertyType type)
        {
            switch (type)
            {
                case PropertyType::Bool:
                    return 1;
                case PropertyType::Int32:
                case PropertyType::UInt32:
                case PropertyType::Float:
                case PropertyType::Enum:
                case PropertyType::Flags:
                    return 4;
                case PropertyType::Asset:
                    return 8;
                case PropertyType::Vec2:
                    return 8;
                case PropertyType::Vec3:
                    return 12;
                case PropertyType::Vec4:
                case PropertyType::Quat:
                    return 16;
                case PropertyType::String:
                    return static_cast<uint32_t>(sizeof(std::string));
            }
            return 0;
        }

        constexpr const char* PropertyTypeName(PropertyType type)
        {
            switch (type)
            {
                case PropertyType::Bool:
                    return "Bool";
                case PropertyType::Int32:
                    return "Int32";
                case PropertyType::UInt32:
                    return "UInt32";
                case PropertyType::Float:
                    return "Float";
                case PropertyType::Vec2:
                    return "Vec2";
                case PropertyType::Vec3:
                    return "Vec3";
                case PropertyType::Vec4:
                    return "Vec4";
                case PropertyType::Quat:
                    return "Quat";
                case PropertyType::String:
                    return "String";
                case PropertyType::Enum:
                    return "Enum";
                case PropertyType::Asset:
                    return "Asset";
                case PropertyType::Flags:
                    return "Flags";
            }
            return "Unknown";
        }

        struct PropertyMeta
        {
            const char* displayName = nullptr;
            const char* tooltip = nullptr;
            const char* const* enumNames = nullptr;
            uint32_t enumCount = 0;
            const uint32_t* enumValues = nullptr;
            uint32_t enumValueCount = 0;
            const char* assetType = nullptr;
            double min = 0.0;
            double max = 0.0;
            double step = 0.0;
            PropertyFlags flags = PropertyFlags::None;
        };

        struct Property
        {
            const char* name;
            PropertyType type;
            uint32_t offset;
            uint32_t size;
            PropertyMeta meta;
        };

        struct DisplayName
        {
            explicit DisplayName(const char* text) : value(text) {}
            const char* value;
        };

        struct Tooltip
        {
            explicit Tooltip(const char* text) : value(text) {}
            const char* value;
        };

        struct EnumNames
        {
            template<size_t N>
            explicit EnumNames(const char* const (&names)[N])
                : values(names), count(static_cast<uint32_t>(N)) {}

            EnumNames(const char* const* names, uint32_t count)
                : values(names), count(count) {}

            const char* const* values;
            uint32_t count;
        };

        struct AssetType
        {
            explicit AssetType(const char* text) : value(text) {}
            const char* value;
        };

        struct EnumValues
        {
            template<size_t N>
            explicit EnumValues(const uint32_t (&values)[N])
                : values(values), count(static_cast<uint32_t>(N)) {}

            EnumValues(const uint32_t* values, uint32_t count)
                : values(values), count(count) {}

            const uint32_t* values;
            uint32_t count;
        };

        struct Range
        {
            Range(double minimum, double maximum, double stepValue = 0.0)
                : minimum(minimum), maximum(maximum), step(stepValue) {}
            double minimum;
            double maximum;
            double step;
        };

        struct Step
        {
            explicit Step(double value) : value(value) {}
            double value;
        };

        struct ReadOnly {};
        struct Hidden {};
        struct ColorFlag {};
        struct AssetPathFlag {};

        inline void ApplyMeta(PropertyMeta& meta, DisplayName value) { meta.displayName = value.value; }
        inline void ApplyMeta(PropertyMeta& meta, Tooltip value) { meta.tooltip = value.value; }
        inline void ApplyMeta(PropertyMeta& meta, EnumNames value)
        {
            meta.enumNames = value.values;
            meta.enumCount = value.count;
        }
        inline void ApplyMeta(PropertyMeta& meta, AssetType value) { meta.assetType = value.value; }
        inline void ApplyMeta(PropertyMeta& meta, EnumValues value)
        {
            meta.enumValues = value.values;
            meta.enumValueCount = value.count;
        }
        inline void ApplyMeta(PropertyMeta& meta, Range value)
        {
            meta.min = value.minimum;
            meta.max = value.maximum;
            if (value.step > 0.0)
                meta.step = value.step;
        }
        inline void ApplyMeta(PropertyMeta& meta, Step value) { meta.step = value.value; }
        inline void ApplyMeta(PropertyMeta& meta, ReadOnly) { meta.flags = meta.flags | PropertyFlags::ReadOnly; }
        inline void ApplyMeta(PropertyMeta& meta, Hidden) { meta.flags = meta.flags | PropertyFlags::Hidden; }
        inline void ApplyMeta(PropertyMeta& meta, ColorFlag) { meta.flags = meta.flags | PropertyFlags::Color; }
        inline void ApplyMeta(PropertyMeta& meta, AssetPathFlag) { meta.flags = meta.flags | PropertyFlags::AssetPath; }

        template<typename... Args>
        PropertyMeta MakeMeta(Args&&... args)
        {
            PropertyMeta meta{};
            (ApplyMeta(meta, std::forward<Args>(args)), ...);
            return meta;
        }

        template<typename C, typename F>
        uint32_t MemberOffset(F C::* member)
        {
            const C* object = reinterpret_cast<const C*>(0x1000);
            return static_cast<uint32_t>(reinterpret_cast<const char*>(&(object->*member)) - reinterpret_cast<const char*>(object));
        }

        template<typename C, typename F>
        Property MakeProperty(const char* name, PropertyType type, F C::* member, PropertyMeta meta)
        {
            return { name, type, MemberOffset(member), static_cast<uint32_t>(sizeof(F)), meta };
        }

        inline void* GetAddress(void* object, const Property& property)
        {
            return static_cast<void*>(static_cast<std::byte*>(object) + property.offset);
        }

        inline const void* GetAddress(const void* object, const Property& property)
        {
            return static_cast<const void*>(static_cast<const std::byte*>(object) + property.offset);
        }

        template<typename T>
        T& Get(void* object, const Property& property)
        {
            return *static_cast<T*>(GetAddress(object, property));
        }

        template<typename T>
        const T& Get(const void* object, const Property& property)
        {
            return *static_cast<const T*>(GetAddress(object, property));
        }

        template<typename T>
        void Set(void* object, const Property& property, const T& value)
        {
            Get<T>(object, property) = value;
        }
    }
}