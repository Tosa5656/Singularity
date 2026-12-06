#include "singularity/graphics/vulkan/shader.h"
#include "singularity/utils/logger.h"

#include <fstream>
#include <stdexcept>
#include <string>

namespace Singularity
{
    namespace Vulkan
    {
        Shader::Shader() = default;

        Shader::Shader(const Device* device, const std::string& filePath)
        {
            if (!device || !device->GetDevice())
                throw std::runtime_error("Cannot create a shader module without a logical device");

            const std::vector<uint32_t> code = ReadFile(filePath);
            Create(device, code.data(), code.size() * sizeof(uint32_t));

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan shader module from " + filePath);
#endif
        }

        Shader::Shader(const Device* device, const uint32_t* code, size_t wordCount)
        {
            if (!device || !device->GetDevice())
                throw std::runtime_error("Cannot create a shader module without a logical device");
            if (!code || wordCount == 0)
                throw std::runtime_error("Cannot create a Vulkan shader module from empty SPIR-V code");

            Create(device, code, wordCount * sizeof(uint32_t));

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan shader module from shader pack");
#endif
        }

        void Shader::Create(const Device* device, const void* code, size_t codeSize)
        {
            vk::ShaderModuleCreateInfo createInfo;
            createInfo.codeSize = codeSize;
            createInfo.pCode = static_cast<const uint32_t*>(code);
            m_shaderModule = vk::raii::ShaderModule(*device->GetDevice(), createInfo);
        }

        std::vector<uint32_t> Shader::ReadFile(const std::string& filePath)
        {
            std::ifstream file(filePath, std::ios::ate | std::ios::binary);
            if (!file.is_open())
                throw std::runtime_error("Failed to open shader file: " + filePath);

            const std::streamoff fileSize = file.tellg();
            if (fileSize <= 0 || fileSize % static_cast<std::streamoff>(sizeof(uint32_t)) != 0)
                throw std::runtime_error("Invalid SPIR-V file: " + filePath);

            std::vector<uint32_t> code(static_cast<size_t>(fileSize) / sizeof(uint32_t));
            file.seekg(0);
            file.read(reinterpret_cast<char*>(code.data()), fileSize);
            if (!file)
                throw std::runtime_error("Failed to read shader file: " + filePath);

            return code;
        }
    }
}