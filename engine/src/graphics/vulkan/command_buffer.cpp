#include "singularity/graphics/vulkan/command_buffer.h"
#include "singularity/graphics/vulkan/uniforms.h"

#include <iostream>
#include <stdexcept>
#include <utility>

namespace Singularity
{
    namespace Vulkan
    {
        CommandBuffer::CommandBuffer() = default;

        CommandBuffer::CommandBuffer(const Device* device,
                                     const SwapChain* swapChain,
                                     const GraphicsPipeline* pipeline,
                                     const VertexBuffer* vertexBuffer,
                                     const IndexBuffer* indexBuffer,
                                     const UniformDescriptorSet* uniformDescriptorSet,
                                     const std::vector<DepthBuffer>* depthBuffers,
                                     uint32_t frameCount)
            : m_device(device),
              m_swapChain(swapChain),
              m_pipeline(pipeline),
              m_vertexBuffer(vertexBuffer),
              m_indexBuffer(indexBuffer),
              m_uniformDescriptorSet(uniformDescriptorSet),
              m_depthBuffers(depthBuffers)
        {
            if (!device || !device->GetDevice())
                throw std::runtime_error("Cannot create a command pool without a logical device");
            if (!swapChain || !swapChain->GetSwapChain())
                throw std::runtime_error("Cannot create command buffers without a swap chain");
            if (!pipeline || !pipeline->GetPipeline())
                throw std::runtime_error("Cannot record commands without a graphics pipeline");
            if (!vertexBuffer || !vertexBuffer->IsValid())
                throw std::runtime_error("Cannot record commands without a vertex buffer");
            if (!indexBuffer || !indexBuffer->IsValid())
                throw std::runtime_error("Cannot record commands without a index buffer");
            if (!uniformDescriptorSet)
                throw std::runtime_error("Cannot record commands without a uniform descriptor set");
            if (!depthBuffers || depthBuffers->size() < frameCount)
                throw std::runtime_error("Cannot record commands without depth buffers");
            if (frameCount == 0)
                throw std::runtime_error("Cannot create command buffers without frames");
            if (uniformDescriptorSet->GetFrameCount() != frameCount)
                throw std::runtime_error("Descriptor set frame count does not match command buffer frame count");

            vk::CommandPoolCreateInfo poolInfo;
            poolInfo.flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer;
            poolInfo.queueFamilyIndex = device->GetGraphicsQueueFamilyIndex();
            m_commandPool = vk::raii::CommandPool(*device->GetDevice(), poolInfo);

            vk::CommandBufferAllocateInfo allocInfo;
            allocInfo.commandPool = static_cast<vk::CommandPool>(m_commandPool);
            allocInfo.level = vk::CommandBufferLevel::ePrimary;
            allocInfo.commandBufferCount = frameCount;

            vk::raii::CommandBuffers commandBuffers(*device->GetDevice(), allocInfo);
            m_commandBuffers = std::move(commandBuffers);

#ifndef NDEBUG
            std::cout << "Created Vulkan command pool and " << frameCount
                      << " primary command buffer(s)" << std::endl;
#endif
        }

        void CommandBuffer::Record(uint32_t imageIndex, uint32_t frameIndex)
        {
            vk::raii::CommandBuffer& commandBuffer = m_commandBuffers.at(frameIndex);
            const vk::CommandBuffer commandBufferHandle = commandBuffer;
            if (!commandBufferHandle)
                throw std::runtime_error("Cannot record commands: command buffer is not allocated");
            if (!m_swapChain || !m_pipeline || !m_vertexBuffer || !m_indexBuffer ||
                !m_uniformDescriptorSet || !m_depthBuffers)
                throw std::runtime_error("Cannot record commands: swap chain, pipeline or geometry resources are missing");
            if (imageIndex >= m_swapChain->GetImageCount())
                throw std::out_of_range("Swap chain image index is out of range");
            if (frameIndex >= m_depthBuffers->size())
                throw std::out_of_range("Depth buffer frame index is out of range");

            const DepthBuffer& depthBuffer = m_depthBuffers->at(frameIndex);
            if (!depthBuffer.IsValid())
                throw std::runtime_error("Cannot record commands: depth buffer is invalid");

            vk::CommandBufferBeginInfo beginInfo;
            commandBuffer.begin(beginInfo);

            TransitionImageLayout(
                commandBuffer,
                imageIndex,
                vk::ImageLayout::eUndefined,
                vk::ImageLayout::eColorAttachmentOptimal,
                {},
                vk::AccessFlagBits2::eColorAttachmentWrite,
                vk::PipelineStageFlagBits2::eColorAttachmentOutput,
                vk::PipelineStageFlagBits2::eColorAttachmentOutput);

            TransitionDepthImageLayout(
                commandBuffer,
                depthBuffer,
                vk::ImageLayout::eDepthStencilAttachmentOptimal,
                vk::ImageLayout::eDepthStencilAttachmentOptimal,
                vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
                vk::AccessFlagBits2::eDepthStencilAttachmentRead |
                    vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
                vk::PipelineStageFlagBits2::eLateFragmentTests,
                vk::PipelineStageFlagBits2::eEarlyFragmentTests |
                    vk::PipelineStageFlagBits2::eLateFragmentTests);

            vk::ClearValue clearColor = vk::ClearColorValue(0.0f, 0.0f, 0.0f, 1.0f);

            vk::RenderingAttachmentInfo attachmentInfo;
            attachmentInfo.imageView = static_cast<vk::ImageView>(m_swapChain->GetImageViews()[imageIndex]);
            attachmentInfo.imageLayout = vk::ImageLayout::eColorAttachmentOptimal;
            attachmentInfo.loadOp = vk::AttachmentLoadOp::eClear;
            attachmentInfo.storeOp = vk::AttachmentStoreOp::eStore;
            attachmentInfo.clearValue = clearColor;

            vk::RenderingAttachmentInfo depthAttachment;
            depthAttachment.imageView = static_cast<vk::ImageView>(**depthBuffer.GetImageView());
            depthAttachment.imageLayout = vk::ImageLayout::eDepthStencilAttachmentOptimal;
            depthAttachment.loadOp = vk::AttachmentLoadOp::eClear;
            depthAttachment.storeOp = vk::AttachmentStoreOp::eDontCare;
            depthAttachment.clearValue.depthStencil = vk::ClearDepthStencilValue(1.0f, 0);

            const vk::Extent2D extent = m_swapChain->GetExtent();

            vk::RenderingInfo renderingInfo;
            renderingInfo.renderArea.offset = vk::Offset2D(0, 0);
            renderingInfo.renderArea.extent = extent;
            renderingInfo.layerCount = 1;
            renderingInfo.colorAttachmentCount = 1;
            renderingInfo.pColorAttachments = &attachmentInfo;
            renderingInfo.pDepthAttachment = &depthAttachment;

            commandBuffer.beginRendering(renderingInfo);
            commandBuffer.bindPipeline(
                vk::PipelineBindPoint::eGraphics,
                static_cast<vk::Pipeline>(*m_pipeline->GetPipeline()));

            const vk::DescriptorSet descriptorSet = m_uniformDescriptorSet->GetDescriptorSet(frameIndex);
            if (!descriptorSet)
                throw std::runtime_error("Cannot record commands: uniform descriptor set is invalid");

            const vk::PipelineLayout pipelineLayout =
                static_cast<vk::PipelineLayout>(*m_pipeline->GetPipelineLayout());
            commandBuffer.bindDescriptorSets(
                vk::PipelineBindPoint::eGraphics,
                pipelineLayout,
                0,
                descriptorSet,
                {});

            const vk::Viewport viewport(
                0.0f, static_cast<float>(extent.height),
                static_cast<float>(extent.width), -static_cast<float>(extent.height),
                0.0f, 1.0f);
            commandBuffer.setViewport(0, viewport);

            const vk::Rect2D scissor(vk::Offset2D(0, 0), extent);
            commandBuffer.setScissor(0, scissor);

            const vk::Buffer vertexBufferHandle = m_vertexBuffer->GetBuffer();
            commandBuffer.bindVertexBuffers(0, vertexBufferHandle, {0});
            const vk::Buffer indexBufferHandle = m_indexBuffer->GetBuffer();
            commandBuffer.bindIndexBuffer(indexBufferHandle, 0, vk::IndexType::eUint32);
            commandBuffer.drawIndexed(m_indexBuffer->GetIndicesCount(), 1, 0, 0, 0);
            commandBuffer.endRendering();

            TransitionImageLayout(
                commandBuffer,
                imageIndex,
                vk::ImageLayout::eColorAttachmentOptimal,
                vk::ImageLayout::ePresentSrcKHR,
                vk::AccessFlagBits2::eColorAttachmentWrite,
                {},
                vk::PipelineStageFlagBits2::eColorAttachmentOutput,
                vk::PipelineStageFlagBits2::eBottomOfPipe);

            commandBuffer.end();
        }

        void CommandBuffer::TransitionImageLayout(vk::raii::CommandBuffer& commandBuffer,
                                                  uint32_t imageIndex,
                                                  vk::ImageLayout oldLayout,
                                                  vk::ImageLayout newLayout,
                                                  vk::AccessFlags2 srcAccessMask,
                                                  vk::AccessFlags2 dstAccessMask,
                                                  vk::PipelineStageFlags2 srcStageMask,
                                                  vk::PipelineStageFlags2 dstStageMask)
        {
            vk::ImageMemoryBarrier2 barrier;
            barrier.srcStageMask = srcStageMask;
            barrier.srcAccessMask = srcAccessMask;
            barrier.dstStageMask = dstStageMask;
            barrier.dstAccessMask = dstAccessMask;
            barrier.oldLayout = oldLayout;
            barrier.newLayout = newLayout;
            barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.image = m_swapChain->GetImages()[imageIndex];
            barrier.subresourceRange.aspectMask = vk::ImageAspectFlagBits::eColor;
            barrier.subresourceRange.baseMipLevel = 0;
            barrier.subresourceRange.levelCount = 1;
            barrier.subresourceRange.baseArrayLayer = 0;
            barrier.subresourceRange.layerCount = 1;

            vk::DependencyInfo dependencyInfo;
            dependencyInfo.imageMemoryBarrierCount = 1;
            dependencyInfo.pImageMemoryBarriers = &barrier;
            commandBuffer.pipelineBarrier2(dependencyInfo);
        }

        void CommandBuffer::TransitionDepthImageLayout(vk::raii::CommandBuffer& commandBuffer,
                                                       const DepthBuffer& depthBuffer,
                                                       vk::ImageLayout oldLayout,
                                                       vk::ImageLayout newLayout,
                                                       vk::AccessFlags2 srcAccessMask,
                                                       vk::AccessFlags2 dstAccessMask,
                                                       vk::PipelineStageFlags2 srcStageMask,
                                                       vk::PipelineStageFlags2 dstStageMask)
        {
            vk::ImageMemoryBarrier2 barrier;
            barrier.srcStageMask = srcStageMask;
            barrier.srcAccessMask = srcAccessMask;
            barrier.dstStageMask = dstStageMask;
            barrier.dstAccessMask = dstAccessMask;
            barrier.oldLayout = oldLayout;
            barrier.newLayout = newLayout;
            barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.image = depthBuffer.GetImage();
            barrier.subresourceRange = vk::ImageSubresourceRange(
                depthBuffer.GetAspectMask(), 0, 1, 0, 1);

            vk::DependencyInfo dependencyInfo;
            dependencyInfo.imageMemoryBarrierCount = 1;
            dependencyInfo.pImageMemoryBarriers = &barrier;
            commandBuffer.pipelineBarrier2(dependencyInfo);
        }
    }
}
