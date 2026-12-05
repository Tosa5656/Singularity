#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>
#include "devices.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Singularity
{
    namespace Vulkan
    {
        class SINGULARITY_EXPORT Shader
        {
        public:
            Shader();
            explicit Shader(const Device* device, const std::string& filePath);
            Shader(const Device* device, const uint32_t* code, size_t wordCount);
            ~Shader() = default;

            Shader(const Shader&) = delete;
            Shader& operator=(const Shader&) = delete;
            Shader(Shader&&) noexcept = default;
            Shader& operator=(Shader&&) noexcept = default;

            vk::raii::ShaderModule* GetShaderModule() { return &m_shaderModule; }
            const vk::raii::ShaderModule* GetShaderModule() const { return &m_shaderModule; }
        private:
            static std::vector<uint32_t> ReadFile(const std::string& filePath);
            void Create(const Device* device, const void* code, size_t codeSize);

            vk::raii::ShaderModule m_shaderModule = nullptr;
        };
    }
}