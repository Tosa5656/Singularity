#include "singularity/graphics/vulkan/graphics_pipeline.h"
#include "singularity/utils/logger.h"

#include <stdexcept>
#include <vector>

namespace Singularity
{
    namespace Vulkan
    {
        GraphicsPipeline::GraphicsPipeline() = default;

        GraphicsPipeline::GraphicsPipeline(const Device* device,
                                           const SwapChain* swapChain,
                                           const Shader* shader,
                                           vk::DescriptorSetLayout descriptorSetLayout,
                                           vk::Format depthFormat,
                                           bool transparent,
                                           vk::Format colorFormat,
                                           vk::PolygonMode polygonMode)
        {
            if (!device || !device->GetDevice())
                throw std::runtime_error("Cannot create a graphics pipeline without a logical device");
            if (!shader || !shader->GetShaderModule())
                throw std::runtime_error("Cannot create a graphics pipeline without a shader module");
            if (!swapChain || !swapChain->GetSwapChain())
                throw std::runtime_error("Cannot create a graphics pipeline without a swap chain");

            vk::PipelineShaderStageCreateInfo vertexStage;
            vertexStage.stage = vk::ShaderStageFlagBits::eVertex;
            vertexStage.module = **shader->GetShaderModule();
            vertexStage.pName = "vertMain";

            vk::PipelineShaderStageCreateInfo fragmentStage;
            fragmentStage.stage = vk::ShaderStageFlagBits::eFragment;
            fragmentStage.module = **shader->GetShaderModule();
            fragmentStage.pName = "fragMain";

            const vk::PipelineShaderStageCreateInfo shaderStages[] = {vertexStage, fragmentStage};

            auto bindingDescription = Vertex::GetBindingDescription();
            auto attributeDescriptions = Vertex::GetAttributeDescriptions();
            vk::PipelineVertexInputStateCreateInfo vertexInputInfo;
            vertexInputInfo.vertexBindingDescriptionCount = 1;
            vertexInputInfo.pVertexBindingDescriptions = &bindingDescription;
            vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size());
            vertexInputInfo.pVertexAttributeDescriptions = attributeDescriptions.data();

            vk::PipelineInputAssemblyStateCreateInfo inputAssembly;
            inputAssembly.topology = vk::PrimitiveTopology::eTriangleList;

            vk::PipelineViewportStateCreateInfo viewportState;
            viewportState.viewportCount = 1;
            viewportState.scissorCount = 1;

            vk::PipelineRasterizationStateCreateInfo rasterizer;
            rasterizer.depthClampEnable = vk::False;
            rasterizer.rasterizerDiscardEnable = vk::False;
            rasterizer.polygonMode = polygonMode;
            rasterizer.cullMode = vk::CullModeFlagBits::eBack;
            rasterizer.frontFace = vk::FrontFace::eCounterClockwise;
            rasterizer.depthBiasEnable = vk::False;
            rasterizer.lineWidth = 1.0f;

            vk::PipelineMultisampleStateCreateInfo multisampling;
            multisampling.rasterizationSamples = vk::SampleCountFlagBits::e1;
            multisampling.sampleShadingEnable = vk::False;

            const bool depthEnabled = depthFormat != vk::Format::eUndefined;

            vk::PipelineDepthStencilStateCreateInfo depthStencil;
            depthStencil.depthTestEnable = depthEnabled ? vk::True : vk::False;
            depthStencil.depthWriteEnable = (depthEnabled && !transparent) ? vk::True : vk::False;
            depthStencil.depthCompareOp = vk::CompareOp::eLess;
            depthStencil.depthBoundsTestEnable = vk::False;
            depthStencil.stencilTestEnable = vk::False;

            vk::PipelineColorBlendAttachmentState colorBlendAttachment;
            colorBlendAttachment.blendEnable = transparent ? vk::True : vk::False;
            colorBlendAttachment.srcColorBlendFactor = vk::BlendFactor::eSrcAlpha;
            colorBlendAttachment.dstColorBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha;
            colorBlendAttachment.colorBlendOp = vk::BlendOp::eAdd;
            colorBlendAttachment.srcAlphaBlendFactor = vk::BlendFactor::eOne;
            colorBlendAttachment.dstAlphaBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha;
            colorBlendAttachment.alphaBlendOp = vk::BlendOp::eAdd;
            colorBlendAttachment.colorWriteMask =
                vk::ColorComponentFlagBits::eR |
                vk::ColorComponentFlagBits::eG |
                vk::ColorComponentFlagBits::eB |
                vk::ColorComponentFlagBits::eA;

            vk::PipelineColorBlendStateCreateInfo colorBlending;
            colorBlending.logicOpEnable = vk::False;
            colorBlending.logicOp = vk::LogicOp::eCopy;
            colorBlending.attachmentCount = 1;
            colorBlending.pAttachments = &colorBlendAttachment;

            const std::vector<vk::DynamicState> dynamicStates = {
                vk::DynamicState::eViewport,
                vk::DynamicState::eScissor
            };

            vk::PipelineDynamicStateCreateInfo dynamicState;
            dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
            dynamicState.pDynamicStates = dynamicStates.data();

            vk::PipelineLayoutCreateInfo pipelineLayoutInfo;
            if (descriptorSetLayout)
            {
                pipelineLayoutInfo.setLayoutCount = 1;
                pipelineLayoutInfo.pSetLayouts = &descriptorSetLayout;
            }
            pipelineLayoutInfo.pushConstantRangeCount = 0;
            m_pipelineLayout = vk::raii::PipelineLayout(*device->GetDevice(), pipelineLayoutInfo);

            const vk::Format effectiveColorFormat = colorFormat != vk::Format::eUndefined
                ? colorFormat
                : swapChain->GetSurfaceFormat().format;

            vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> createInfoChain;
            auto& pipelineInfo = createInfoChain.get<vk::GraphicsPipelineCreateInfo>();
            pipelineInfo.stageCount = 2;
            pipelineInfo.pStages = shaderStages;
            pipelineInfo.pVertexInputState = &vertexInputInfo;
            pipelineInfo.pInputAssemblyState = &inputAssembly;
            pipelineInfo.pViewportState = &viewportState;
            pipelineInfo.pRasterizationState = &rasterizer;
            pipelineInfo.pMultisampleState = &multisampling;
            pipelineInfo.pDepthStencilState = &depthStencil;
            pipelineInfo.pColorBlendState = &colorBlending;
            pipelineInfo.pDynamicState = &dynamicState;
            pipelineInfo.layout = static_cast<vk::PipelineLayout>(m_pipelineLayout);
            pipelineInfo.renderPass = nullptr;

            auto& renderingInfo = createInfoChain.get<vk::PipelineRenderingCreateInfo>();
            renderingInfo.colorAttachmentCount = 1;
            renderingInfo.pColorAttachmentFormats = &effectiveColorFormat;
            renderingInfo.depthAttachmentFormat = depthFormat;

            m_pipeline = vk::raii::Pipeline(
                *device->GetDevice(),
                nullptr,
                pipelineInfo);

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan graphics pipeline");
#endif
        }
    }
}