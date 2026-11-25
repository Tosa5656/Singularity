#pragma once

#include "singularity/singularity_info.h"
#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>

namespace Singularity
{
    namespace Vulkan
    {
        struct SINGULARITY_EXPORT InstanceProperties
        {
            std::string application_name;
            uint32_t application_version;
        };

        class SINGULARITY_EXPORT Instance
        {
        public:
            explicit Instance(const InstanceProperties& properties = InstanceProperties());
            ~Instance();

            Instance(const Instance&) = delete;
            Instance& operator=(const Instance&) = delete;
            Instance(Instance&&) noexcept;
            Instance& operator=(Instance&&) noexcept;

            vk::raii::Context* GetContext() { return &m_context; };
            vk::raii::Instance* GetInstance() { return &m_instance; };
        private:
            vk::raii::Context m_context;
            vk::raii::Instance m_instance = nullptr;

            InstanceProperties m_properties;
        };
    }
}