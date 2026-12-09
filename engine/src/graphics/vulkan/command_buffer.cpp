#include "singularity/graphics/vulkan/command_buffer.h"
#include "singularity/graphics/vulkan/uniforms.h"
#include "singularity/utils/logger.h"

#include <stdexcept>
#include <string>
#include <utility>

namespace Singularity
{
    namespace Vulkan
    {
        CommandBuffer::CommandBuffer() = default;

        CommandBuffer::CommandBuffer(const Device* device,
                                     const SwapChain* swapChain,
                                     const GraphicsPipeline* pipeline,
                                     const std::vector<DepthBuffer>* depthBuffers,
                                     uint32_t frameCount,
                                     const GraphicsPipeline* transparentPipeline)
            : m_device(device),
              m_swapChain(swapChain),
              m_pipeline(pipeline),
              m_transparentPipeline(transparentPipeline),
              m_depthBuffers(depthBuffers)
        {
            if (!device || !device->GetDevice())
                throw std::runtime_error("Cannot create a command pool without a logical device");
            if (!swapChain || !swapChain->GetSwapChain())
                throw std::runtime_error("Cannot create command buffers without a swap chain");
            if (!pipeline || !pipeline->IsValid())
                throw std::runtime_error("Cannot record commands without a graphics pipeline");
            if (!depthBuffers || depthBuffers->size() < frameCount)
                throw std::runtime_error("Cannot record commands without depth buffers");
            if (frameCount == 0)
                throw std::runtime_error("Cannot create command buffers without frames");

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
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan command pool and " + std::to_string(frameCount) + " primary command buffer(s)");
#endif
        }

        void CommandBuffer::Record(uint32_t imageIndex,
                                   uint32_t frameIndex,
                                   const std::vector<MeshDrawCommand>& draws,
                                   const OffscreenTargetInfo* offscreen,
                                   const OverlayCallback& overlay)
        {
            vk::raii::CommandBuffer& commandBuffer = m_commandBuffers.at(frameIndex);
            const vk::CommandBuffer commandBufferHandle = commandBuffer;
            if (!commandBufferHandle)
                throw std::runtime_error("Cannot record commands: command buffer is not allocated");
            if (!m_swapChain || !m_pipeline || !m_depthBuffers)
                throw std::runtime_error("Cannot record commands: swap chain, pipeline or depth buffers are missing");
            if (imageIndex >= m_swapChain->GetImageCount())
                throw std::out_of_range("Swap chain image index is out of range");
            if (frameIndex >= m_depthBuffers->size())
                throw std::out_of_range("Depth buffer frame index is out of range");

            const DepthBuffer& depthBuffer = m_depthBuffers->at(frameIndex);
            if (!depthBuffer.IsValid())
                throw std::runtime_error("Cannot record commands: depth buffer is invalid");

            vk::CommandBufferBeginInfo beginInfo;
            commandBuffer.begin(beginInfo);

            if (offscreen)
                RecordOffscreen(commandBuffer, imageIndex, frameIndex, *offscreen, draws, overlay);
            else
                RecordSwapChain(commandBuffer, imageIndex, frameIndex, depthBuffer, draws, overlay);

            commandBuffer.end();
        }

        void CommandBuffer::RecordSwapChain(vk::raii::CommandBuffer& commandBuffer,
                                            uint32_t imageIndex,
                                            uint32_t frameIndex,
                                            const DepthBuffer& depthBuffer,
                                            const std::vector<MeshDrawCommand>& draws,
                                            const OverlayCallback& overlay)
        {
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

            const vk::Viewport viewport(
                0.0f, static_cast<float>(extent.height),
                static_cast<float>(extent.width), -static_cast<float>(extent.height),
                0.0f, 1.0f);
            commandBuffer.setViewport(0, viewport);

            const vk::Rect2D scissor(vk::Offset2D(0, 0), extent);
            commandBuffer.setScissor(0, scissor);

            RecordDraws(commandBuffer, frameIndex, draws, m_pipeline, m_transparentPipeline);
            commandBuffer.endRendering();

            if (overlay)
                RecordOverlay(commandBuffer, imageIndex, overlay, false);

            TransitionImageLayout(
                commandBuffer,
                imageIndex,
                vk::ImageLayout::eColorAttachmentOptimal,
                vk::ImageLayout::ePresentSrcKHR,
                vk::AccessFlagBits2::eColorAttachmentWrite,
                {},
                vk::PipelineStageFlagBits2::eColorAttachmentOutput,
                vk::PipelineStageFlagBits2::eBottomOfPipe);
        }

        void CommandBuffer::RecordOffscreen(vk::raii::CommandBuffer& commandBuffer,
                                            uint32_t imageIndex,
                                            uint32_t frameIndex,
                                            const OffscreenTargetInfo& target,
                                            const std::vector<MeshDrawCommand>& draws,
                                            const OverlayCallback& overlay)
        {
            if (!target.colorImage || !target.colorView ||
                !target.opaquePipeline || !target.opaquePipeline->IsValid() ||
                target.extent.width == 0 || target.extent.height == 0)
            {
                throw std::runtime_error(
                    "Cannot record offscreen commands: render target attachments or pipelines are missing");
            }

            const vk::ImageSubresourceRange colorRange(
                vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1);

            {
                const bool firstUse = target.colorLayout == vk::ImageLayout::eUndefined;
                vk::ImageMemoryBarrier2 barrier;
                barrier.srcStageMask = firstUse
                    ? vk::PipelineStageFlagBits2::eTopOfPipe
                    : vk::PipelineStageFlagBits2::eFragmentShader;
                barrier.srcAccessMask = firstUse
                    ? vk::AccessFlags2{}
                    : vk::AccessFlagBits2::eShaderRead;
                barrier.dstStageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput;
                barrier.dstAccessMask = vk::AccessFlagBits2::eColorAttachmentWrite;
                barrier.oldLayout = target.colorLayout;
                barrier.newLayout = vk::ImageLayout::eColorAttachmentOptimal;
                barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.image = target.colorImage;
                barrier.subresourceRange = colorRange;

                vk::DependencyInfo dependencyInfo;
                dependencyInfo.imageMemoryBarrierCount = 1;
                dependencyInfo.pImageMemoryBarriers = &barrier;
                commandBuffer.pipelineBarrier2(dependencyInfo);
            }

            if (target.depthImage && target.depthView)
            {
                TransitionImageLayout(
                    commandBuffer,
                    target.depthImage,
                    vk::ImageSubresourceRange(
                        vk::ImageAspectFlagBits::eDepth, 0, 1, 0, 1),
                    vk::ImageLayout::eDepthStencilAttachmentOptimal,
                    vk::ImageLayout::eDepthStencilAttachmentOptimal,
                    vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
                    vk::AccessFlagBits2::eDepthStencilAttachmentRead |
                        vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
                    vk::PipelineStageFlagBits2::eLateFragmentTests,
                    vk::PipelineStageFlagBits2::eEarlyFragmentTests |
                        vk::PipelineStageFlagBits2::eLateFragmentTests);
            }

            vk::ClearColorValue clearColor = vk::ClearColorValue(0.0f, 0.0f, 0.0f, 1.0f);

            vk::RenderingAttachmentInfo colorAttachment;
            colorAttachment.imageView = target.colorView;
            colorAttachment.imageLayout = vk::ImageLayout::eColorAttachmentOptimal;
            colorAttachment.loadOp = vk::AttachmentLoadOp::eClear;
            colorAttachment.storeOp = vk::AttachmentStoreOp::eStore;
            colorAttachment.clearValue = clearColor;

            vk::RenderingAttachmentInfo depthAttachment;
            depthAttachment.imageView = target.depthView;
            depthAttachment.imageLayout = vk::ImageLayout::eDepthStencilAttachmentOptimal;
            depthAttachment.loadOp = vk::AttachmentLoadOp::eClear;
            depthAttachment.storeOp = vk::AttachmentStoreOp::eStore;
            depthAttachment.clearValue.depthStencil = vk::ClearDepthStencilValue(1.0f, 0);

            vk::RenderingInfo renderingInfo;
            renderingInfo.renderArea.offset = vk::Offset2D(0, 0);
            renderingInfo.renderArea.extent = target.extent;
            renderingInfo.layerCount = 1;
            renderingInfo.colorAttachmentCount = 1;
            renderingInfo.pColorAttachments = &colorAttachment;
            renderingInfo.pDepthAttachment = target.depthView ? &depthAttachment : nullptr;

            commandBuffer.beginRendering(renderingInfo);
            commandBuffer.bindPipeline(
                vk::PipelineBindPoint::eGraphics,
                static_cast<vk::Pipeline>(*target.opaquePipeline->GetPipeline()));

            const vk::Viewport viewport(
                0.0f, static_cast<float>(target.extent.height),
                static_cast<float>(target.extent.width), -static_cast<float>(target.extent.height),
                0.0f, 1.0f);
            commandBuffer.setViewport(0, viewport);

            const vk::Rect2D scissor(vk::Offset2D(0, 0), target.extent);
            commandBuffer.setScissor(0, scissor);

            RecordDraws(commandBuffer, frameIndex, draws, target.opaquePipeline, target.transparentPipeline);
            commandBuffer.endRendering();

            {
                vk::ImageMemoryBarrier2 barrier;
                barrier.srcStageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput;
                barrier.srcAccessMask = vk::AccessFlagBits2::eColorAttachmentWrite;
                barrier.dstStageMask = vk::PipelineStageFlagBits2::eTransfer;
                barrier.dstAccessMask = vk::AccessFlagBits2::eTransferRead;
                barrier.oldLayout = vk::ImageLayout::eColorAttachmentOptimal;
                barrier.newLayout = vk::ImageLayout::eTransferSrcOptimal;
                barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.image = target.colorImage;
                barrier.subresourceRange = colorRange;

                vk::DependencyInfo dependencyInfo;
                dependencyInfo.imageMemoryBarrierCount = 1;
                dependencyInfo.pImageMemoryBarriers = &barrier;
                commandBuffer.pipelineBarrier2(dependencyInfo);
            }

            TransitionImageLayout(
                commandBuffer,
                imageIndex,
                vk::ImageLayout::eUndefined,
                vk::ImageLayout::eTransferDstOptimal,
                {},
                vk::AccessFlagBits2::eTransferWrite,
                vk::PipelineStageFlagBits2::eTransfer,
                vk::PipelineStageFlagBits2::eTransfer);

            const vk::Extent2D windowExtent = m_swapChain->GetExtent();
            vk::ImageBlit region;
            region.srcSubresource = vk::ImageSubresourceLayers(vk::ImageAspectFlagBits::eColor, 0, 0, 1);
            region.srcOffsets[0] = vk::Offset3D(0, 0, 0);
            region.srcOffsets[1] = vk::Offset3D(
                static_cast<int32_t>(target.extent.width), static_cast<int32_t>(target.extent.height), 1);
            region.dstSubresource = region.srcSubresource;
            region.dstOffsets[0] = vk::Offset3D(0, 0, 0);
            region.dstOffsets[1] = vk::Offset3D(
                static_cast<int32_t>(windowExtent.width), static_cast<int32_t>(windowExtent.height), 1);
            commandBuffer.blitImage(
                target.colorImage, vk::ImageLayout::eTransferSrcOptimal,
                m_swapChain->GetImages()[imageIndex], vk::ImageLayout::eTransferDstOptimal,
                region, vk::Filter::eLinear);

            TransitionImageLayout(
                commandBuffer, target.colorImage, colorRange,
                vk::ImageLayout::eTransferSrcOptimal, vk::ImageLayout::eShaderReadOnlyOptimal,
                vk::AccessFlagBits2::eTransferRead, vk::AccessFlagBits2::eShaderRead,
                vk::PipelineStageFlagBits2::eTransfer, vk::PipelineStageFlagBits2::eFragmentShader);

            if (overlay)
            {
                RecordOverlay(commandBuffer, imageIndex, overlay, true);

                TransitionImageLayout(
                    commandBuffer,
                    imageIndex,
                    vk::ImageLayout::eColorAttachmentOptimal,
                    vk::ImageLayout::ePresentSrcKHR,
                    vk::AccessFlagBits2::eColorAttachmentWrite,
                    {},
                    vk::PipelineStageFlagBits2::eColorAttachmentOutput,
                    vk::PipelineStageFlagBits2::eBottomOfPipe);
            }
            else
            {
                TransitionImageLayout(
                    commandBuffer,
                    imageIndex,
                    vk::ImageLayout::eTransferDstOptimal,
                    vk::ImageLayout::ePresentSrcKHR,
                    vk::AccessFlagBits2::eTransferWrite,
                    {},
                    vk::PipelineStageFlagBits2::eTransfer,
                    vk::PipelineStageFlagBits2::eBottomOfPipe);
            }
        }

        void CommandBuffer::RecordOverlay(vk::raii::CommandBuffer& commandBuffer,
                                          uint32_t imageIndex,
                                          const OverlayCallback& overlay,
                                          bool fromTransfer)
        {
            if (fromTransfer)
            {
                TransitionImageLayout(
                    commandBuffer,
                    imageIndex,
                    vk::ImageLayout::eTransferDstOptimal,
                    vk::ImageLayout::eColorAttachmentOptimal,
                    vk::AccessFlagBits2::eTransferWrite,
                    vk::AccessFlagBits2::eColorAttachmentRead |
                        vk::AccessFlagBits2::eColorAttachmentWrite,
                    vk::PipelineStageFlagBits2::eTransfer,
                    vk::PipelineStageFlagBits2::eColorAttachmentOutput);
            }
            else
            {
                TransitionImageLayout(
                    commandBuffer,
                    imageIndex,
                    vk::ImageLayout::eColorAttachmentOptimal,
                    vk::ImageLayout::eColorAttachmentOptimal,
                    vk::AccessFlagBits2::eColorAttachmentWrite,
                    vk::AccessFlagBits2::eColorAttachmentRead |
                        vk::AccessFlagBits2::eColorAttachmentWrite,
                    vk::PipelineStageFlagBits2::eColorAttachmentOutput,
                    vk::PipelineStageFlagBits2::eColorAttachmentOutput);
            }

            const vk::Extent2D extent = m_swapChain->GetExtent();

            vk::RenderingAttachmentInfo attachmentInfo;
            attachmentInfo.imageView = static_cast<vk::ImageView>(m_swapChain->GetImageViews()[imageIndex]);
            attachmentInfo.imageLayout = vk::ImageLayout::eColorAttachmentOptimal;
            attachmentInfo.loadOp = vk::AttachmentLoadOp::eLoad;
            attachmentInfo.storeOp = vk::AttachmentStoreOp::eStore;

            vk::RenderingInfo renderingInfo;
            renderingInfo.renderArea.offset = vk::Offset2D(0, 0);
            renderingInfo.renderArea.extent = extent;
            renderingInfo.layerCount = 1;
            renderingInfo.colorAttachmentCount = 1;
            renderingInfo.pColorAttachments = &attachmentInfo;

            commandBuffer.beginRendering(renderingInfo);
            overlay(static_cast<vk::CommandBuffer>(commandBuffer));
            commandBuffer.endRendering();
        }

        void CommandBuffer::RecordDraws(vk::raii::CommandBuffer& commandBuffer,
                                        uint32_t frameIndex,
                                        const std::vector<MeshDrawCommand>& draws,
                                        const GraphicsPipeline* opaquePipeline,
                                        const GraphicsPipeline* transparentPipeline)
        {
            const GraphicsPipeline* currentPipeline = opaquePipeline;

            const vk::PipelineLayout pipelineLayout =
                static_cast<vk::PipelineLayout>(*opaquePipeline->GetPipelineLayout());

            for (const MeshDrawCommand& draw : draws)
            {
                if (!draw.vertexBuffer || !draw.indexBuffer || !draw.descriptorSet)
                    continue;

                const GraphicsPipeline* desiredPipeline = draw.pipeline ? draw.pipeline : ((draw.transparent && transparentPipeline) ? transparentPipeline : opaquePipeline);
                if (desiredPipeline != currentPipeline)
                {
                    commandBuffer.bindPipeline(
                        vk::PipelineBindPoint::eGraphics,
                        static_cast<vk::Pipeline>(*desiredPipeline->GetPipeline()));
                    currentPipeline = desiredPipeline;
                }

                const vk::Buffer drawVertexBuffer = draw.vertexBuffer->GetBuffer();
                commandBuffer.bindVertexBuffers(0, drawVertexBuffer, {0});
                const vk::Buffer drawIndexBuffer = draw.indexBuffer->GetBuffer();
                commandBuffer.bindIndexBuffer(drawIndexBuffer, 0, vk::IndexType::eUint32);

                const vk::DescriptorSet drawDescriptorSet =
                    draw.descriptorSet->GetDescriptorSet(frameIndex);
                commandBuffer.bindDescriptorSets(
                    vk::PipelineBindPoint::eGraphics,
                    pipelineLayout,
                    0,
                    drawDescriptorSet,
                    {draw.dynamicOffset});

                commandBuffer.drawIndexed(
                    draw.indexBuffer->GetIndicesCount(), 1, 0, 0, 0);
            }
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

        void CommandBuffer::TransitionImageLayout(vk::raii::CommandBuffer& commandBuffer,
                                                  vk::Image image,
                                                  const vk::ImageSubresourceRange& subresourceRange,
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
            barrier.image = image;
            barrier.subresourceRange = subresourceRange;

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
