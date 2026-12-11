#include "singularity/graphics/vulkan/vulkan.h"
#include "singularity/core/application.h"
#include "singularity/graphics/window.h"
#ifdef SINGULARITY_ENABLE_DEBUG
#include "singularity/debug/debug.h"
#endif
#include "singularity/utils/resources.h"
#include "singularity/utils/logger.h"

#ifdef SINGULARITY_ENABLE_DEBUG
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>
#endif

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>

namespace Singularity
{
    namespace Vulkan
    {
        namespace
        {
            constexpr uint32_t kInitialSceneUniformCapacity = 256;
            constexpr uint32_t kMaxSceneMaterials = 4096;
            constexpr uint64_t kGpuCacheGraceFrames = 120;
            constexpr uint64_t kTextureRetryFrames = 120;

            vk::DeviceSize AlignUp(vk::DeviceSize value, vk::DeviceSize alignment)
            {
                if (alignment == 0)
                    return value;

                return ((value + alignment - 1) / alignment) * alignment;
            }
        }

        VulkanRenderPipeline::VulkanRenderPipeline() {}

        VulkanRenderPipeline::~VulkanRenderPipeline() = default;

        void VulkanRenderPipeline::Init(ApplicationProperties* application_properties, Window* window)
        {
            RenderPipeline::Init(application_properties, window);

            if (!m_instance)
                throw std::runtime_error("VulkanRenderPipeline has no Vulkan instance; create it in Application first");
            if (!window)
                throw std::runtime_error("VulkanRenderPipeline requires a window to create a surface");

            m_surface = Surface(window, m_instance);
            m_physicalDevice = PhysicalDevice(m_instance, *m_surface.GetSurface());
            m_device = Device(m_instance, &m_physicalDevice, m_surface);
            m_allocator = Allocator(m_instance, &m_physicalDevice, &m_device);
            m_swapChain = SwapChain(window, &m_physicalDevice, m_device, m_surface);
            const vk::Format depthFormat = DepthBuffer::FindDepthFormat(*m_physicalDevice.GetDevice());
            m_depthFormat = depthFormat;
            m_depthBuffers.reserve(MaxFramesInFlight);
            for (uint32_t index = 0; index < MaxFramesInFlight; ++index)
                m_depthBuffers.emplace_back(
                    &m_allocator, &m_device, m_swapChain.GetExtent(), depthFormat);
            m_shaderPack = std::make_unique<Utils::ShaderPackReader>(
                Utils::ResourceManager::LoadShaderPack("shaders/shaders.spk"));
            const std::optional<Utils::ShaderBlobView> vertexShader =
                m_shaderPack->GetShader(Utils::ShaderAPI::Vulkan, Utils::ShaderStage::Vertex);

            if (!vertexShader
                || vertexShader->size == 0
                || vertexShader->size % sizeof(uint32_t) != 0)
            {
                throw std::runtime_error("Vulkan shaders are missing from shaders/shaders.spk");
            }

            m_shader = Shader(
                &m_device,
                vertexShader->AsSpirv(),
                vertexShader->size / sizeof(uint32_t));

            m_uniformDescriptorSetLayout = UniformDescriptorSetLayout(&m_device, {
                UniformDescriptorSetLayout::DefaultUniformBinding(),
                UniformDescriptorSetLayout::DefaultTextureBinding(1)
            });

            const vk::PhysicalDeviceLimits limits =
                m_physicalDevice.GetDevice()->getProperties().limits;
            const vk::DeviceSize uniformAlignment =
                std::max<vk::DeviceSize>(1, limits.minUniformBufferOffsetAlignment);
            m_sceneUniformStride = AlignUp(
                static_cast<vk::DeviceSize>(sizeof(UniformBufferObject)), uniformAlignment);

            const uint32_t maxDescriptorSets = (kMaxSceneMaterials + 1) * MaxFramesInFlight;
            const std::array<vk::DescriptorPoolSize, 2> poolSizes = {
                vk::DescriptorPoolSize{vk::DescriptorType::eUniformBufferDynamic, maxDescriptorSets},
                vk::DescriptorPoolSize{vk::DescriptorType::eCombinedImageSampler, maxDescriptorSets}
            };

            vk::DescriptorPoolCreateInfo poolInfo;
            poolInfo.flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet;
            poolInfo.maxSets = maxDescriptorSets;
            poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
            poolInfo.pPoolSizes = poolSizes.data();
            m_sceneDescriptorPool = vk::raii::DescriptorPool(*m_device.GetDevice(), poolInfo);

            CreateSceneUniformBuffer(kInitialSceneUniformCapacity);

            m_texture = Texture(&m_allocator, &m_device, CreateWhiteTextureData());
            m_sampler = Sampler(&m_device, Singularity::SamplerCreateInfo{
                TextureFilter::eLinear,
                TextureFilter::eLinear,
                TextureMipmapMode::eLinear,
                TextureWrap::eRepeat,
                TextureWrap::eRepeat,
                TextureWrap::eRepeat,
                0.0f,
                1000.0f,
                16.0f,
                TextureCompareOp::eNone
            });

            m_graphicsPipeline = GraphicsPipeline(
                &m_device,
                &m_swapChain,
                &m_shader,
                **m_uniformDescriptorSetLayout.GetDescriptorSetLayout(),
                depthFormat,
                false,
                m_swapChain.GetSurfaceFormat().format,
                GetScenePolygonMode());
            m_transparentPipeline = GraphicsPipeline(
                &m_device,
                &m_swapChain,
                &m_shader,
                **m_uniformDescriptorSetLayout.GetDescriptorSetLayout(),
                depthFormat,
                true,
                m_swapChain.GetSurfaceFormat().format,
                GetScenePolygonMode());
            m_commandBuffers = CommandBuffer(
                &m_device,
                &m_swapChain,
                &m_graphicsPipeline,
                &m_depthBuffers,
                MaxFramesInFlight,
                &m_transparentPipeline);
            m_syncObjects = SyncObjects(&m_device, m_swapChain.GetImageCount());
            m_activeColorFormat = m_swapChain.GetSurfaceFormat().format;
            m_currentFrame = 0;
        }

#ifdef SINGULARITY_ENABLE_DEBUG
        bool VulkanRenderPipeline::InitDebug(Debug& debug)
        {
            if (!m_instance || !m_device.GetDevice() || !m_swapChain.GetSwapChain() || !m_window)
                return false;

            SDL_Window* sdlWindow = static_cast<SDL_Window*>(m_window->GetBackendHandle());
            if (!ImGui_ImplSDL3_InitForVulkan(sdlWindow))
                return false;

            const vk::raii::Instance& instance = *m_instance->GetInstance();
            const VkInstance rawInstance = static_cast<VkInstance>(*instance);
            const VkPhysicalDevice rawPhysicalDevice = static_cast<VkPhysicalDevice>(**m_physicalDevice.GetDevice());
            const VkDevice rawDevice = static_cast<VkDevice>(**m_device.GetDevice());
            const VkQueue rawQueue = static_cast<VkQueue>(**m_device.GetGraphicsQueue());

            struct LoaderContext
            {
                VkInstance instance = VK_NULL_HANDLE;
            };

            const LoaderContext loader{ rawInstance };
            const bool loaded = ImGui_ImplVulkan_LoadFunctions(
                VK_API_VERSION_1_3,
                [](const char* functionName, void* userData) -> PFN_vkVoidFunction
                {
                    const LoaderContext* context = static_cast<const LoaderContext*>(userData);
                    return vkGetInstanceProcAddr(context->instance, functionName);
                },
                const_cast<LoaderContext*>(&loader));

            if (!loaded)
            {
                ImGui_ImplSDL3_Shutdown();
                return false;
            }

            VkFormat colorFormat = static_cast<VkFormat>(m_swapChain.GetSurfaceFormat().format);

            ImGui_ImplVulkan_InitInfo info{};
            info.ApiVersion = VK_API_VERSION_1_3;
            info.Instance = rawInstance;
            info.PhysicalDevice = rawPhysicalDevice;
            info.Device = rawDevice;
            info.QueueFamily = m_device.GetGraphicsQueueFamilyIndex();
            info.Queue = rawQueue;
            info.DescriptorPoolSize = 64;
            info.MinImageCount = 2;
            info.ImageCount = m_swapChain.GetImageCount();
            info.UseDynamicRendering = true;
            info.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
            info.PipelineInfoMain.PipelineRenderingCreateInfo.sType =
                VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR;
            info.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
            info.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats = &colorFormat;

            if (!ImGui_ImplVulkan_Init(&info))
            {
                ImGui_ImplSDL3_Shutdown();
                return false;
            }

            m_debug = &debug;
            return true;
        }

        void VulkanRenderPipeline::ShutdownDebug(Debug& debug)
        {
            (void)debug;

            if (m_device.GetDevice())
                m_device.GetDevice()->waitIdle();

            ImGui_ImplVulkan_Shutdown();
            ImGui_ImplSDL3_Shutdown();
            m_debug = nullptr;
        }

        void VulkanRenderPipeline::NewDebugFrame(Debug& debug)
        {
            (void)debug;
            ImGui_ImplVulkan_NewFrame();
        }

        bool VulkanRenderPipeline::ReloadTexture(const std::string& path)
        {
            if (path.empty())
                return false;

            if (m_device.GetDevice())
                m_device.GetDevice()->waitIdle();

            m_sceneTextures.erase(path);

            for (auto& [materialId, material] : m_sceneMaterials)
            {
                (void)materialId;
                if (material.texturePath != path)
                    continue;

                material.texture.reset();
                material.textureBound = false;
            }

            return true;
        }

        bool VulkanRenderPipeline::ReloadShaderPack()
        {
            if (!m_shaderPack)
                return false;

            if (m_device.GetDevice())
                m_device.GetDevice()->waitIdle();

            try
            {
                if (!m_shaderPack->LoadFromFile("shaders/shaders.spk"))
                {
                    Utils::Logger::LogWarning("Vulkan", "Failed to reload shaders/shaders.spk");
                    return false;
                }
            }
            catch (const std::exception& exception)
            {
                Utils::Logger::LogWarning("Vulkan",
                    "Failed to reload shaders/shaders.spk: " + std::string(exception.what()));
                return false;
            }

            m_sceneShaders.clear();
            return true;
        }

        void VulkanRenderPipeline::WaitDebugIdle()
        {
            if (m_device.GetDevice())
                m_device.GetDevice()->waitIdle();
        }

        void VulkanRenderPipeline::SetWireframe(bool enabled)
        {
            if (enabled && m_isInitialized &&
                !m_physicalDevice.GetDevice()->getFeatures().fillModeNonSolid)
            {
                Utils::Logger::LogWarning("Vulkan", "Wireframe is not supported by this GPU");
                return;
            }
            m_wireframe = enabled;
        }

        bool VulkanRenderPipeline::IsWireframe()
        {
            return m_wireframe;
        }
#endif

#ifdef SINGULARITY_ENABLE_DEBUG
        void VulkanRenderPipeline::RefreshWireframePipelines()
        {
            if (m_wireframe == m_appliedWireframe)
                return;

            m_device.GetDevice()->waitIdle();
            m_appliedWireframe = m_wireframe;
            m_sceneDraws.clear();
            m_commandBuffers = CommandBuffer();
            m_sceneShaders.clear();
            m_targetGraphicsPipeline = GraphicsPipeline();
            m_targetTransparentPipeline = GraphicsPipeline();
            m_graphicsPipeline = GraphicsPipeline(
                &m_device, &m_swapChain, &m_shader,
                **m_uniformDescriptorSetLayout.GetDescriptorSetLayout(),
                m_depthFormat, false, m_swapChain.GetSurfaceFormat().format,
                GetScenePolygonMode());
            m_transparentPipeline = GraphicsPipeline(
                &m_device, &m_swapChain, &m_shader,
                **m_uniformDescriptorSetLayout.GetDescriptorSetLayout(),
                m_depthFormat, true, m_swapChain.GetSurfaceFormat().format,
                GetScenePolygonMode());
            m_commandBuffers = CommandBuffer(
                &m_device, &m_swapChain, &m_graphicsPipeline, &m_depthBuffers,
                MaxFramesInFlight, &m_transparentPipeline);
        }
#endif

        vk::PolygonMode VulkanRenderPipeline::GetScenePolygonMode() const
        {
#ifdef SINGULARITY_ENABLE_DEBUG
            return m_appliedWireframe ? vk::PolygonMode::eLine : vk::PolygonMode::eFill;
#else
            return vk::PolygonMode::eFill;
#endif
        }

        void VulkanRenderPipeline::LoadLibrary()
        {
            static bool loaded = false;
            if (loaded)
                return;

            if (!SDL_Vulkan_LoadLibrary(nullptr))
                throw std::runtime_error(std::string("Failed to load Vulkan library: ") + SDL_GetError());

            auto vkGetInstanceProcAddr =
                reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());
            if (!vkGetInstanceProcAddr)
                throw std::runtime_error(std::string("Failed to get vkGetInstanceProcAddr: ") + SDL_GetError());

            volkInitializeCustom(vkGetInstanceProcAddr);
            loaded = true;
        }

        std::unique_ptr<Instance> VulkanRenderPipeline::CreateInstance(const ApplicationProperties& application_properties)
        {
            InstanceProperties instance_properties;
            instance_properties.application_name = application_properties.title;
            instance_properties.application_version = VK_MAKE_VERSION(
                application_properties.version.major,
                application_properties.version.minor,
                application_properties.version.patch
            );

            return std::make_unique<Instance>(instance_properties);
        }

        void VulkanRenderPipeline::RefreshSwapChain()
        {
            if (m_device.GetDevice())
                m_device.GetDevice()->waitIdle();

            if (!m_swapChain.Recreate())
                return;

            m_commandBuffers = CommandBuffer();
            m_graphicsPipeline = GraphicsPipeline();
            m_transparentPipeline = GraphicsPipeline();
            m_sceneShaders.clear();

            m_depthBuffers.clear();
            const vk::Format depthFormat = DepthBuffer::FindDepthFormat(*m_physicalDevice.GetDevice());
            m_depthFormat = depthFormat;
            m_depthBuffers.reserve(MaxFramesInFlight);
            for (uint32_t index = 0; index < MaxFramesInFlight; ++index)
                m_depthBuffers.emplace_back(
                    &m_allocator, &m_device, m_swapChain.GetExtent(), depthFormat);

            m_graphicsPipeline = GraphicsPipeline(
                &m_device,
                &m_swapChain,
                &m_shader,
                **m_uniformDescriptorSetLayout.GetDescriptorSetLayout(),
                depthFormat,
                false,
                m_swapChain.GetSurfaceFormat().format,
                GetScenePolygonMode());
            m_transparentPipeline = GraphicsPipeline(
                &m_device,
                &m_swapChain,
                &m_shader,
                **m_uniformDescriptorSetLayout.GetDescriptorSetLayout(),
                depthFormat,
                true,
                m_swapChain.GetSurfaceFormat().format,
                GetScenePolygonMode());
            m_commandBuffers = CommandBuffer(
                &m_device,
                &m_swapChain,
                &m_graphicsPipeline,
                &m_depthBuffers,
                MaxFramesInFlight,
                &m_transparentPipeline);
            m_targetGraphicsPipeline = GraphicsPipeline();
            m_targetTransparentPipeline = GraphicsPipeline();
            m_activeColorFormat = m_swapChain.GetSurfaceFormat().format;
            m_targetColorFormat = vk::Format::eUndefined;
            m_syncObjects.ResizeImages(m_swapChain.GetImageCount());

            if (m_window)
                m_window->ConsumeFramebufferResize();
        }

        void VulkanRenderPipeline::UpdateSceneUniformBuffers(uint32_t frameIndex,
                                                             const SceneDrawData& sceneData,
                                                             const vk::Extent2D& extent)
        {
            if (extent.width == 0 || extent.height == 0)
                return;

            UniformBufferObject base{};
            base.view = sceneData.view;
            base.projection = sceneData.projection;
            base.viewPosition = glm::vec4(sceneData.cameraPosition, 1.0f);
            FillLightData(base, sceneData.lights);

            size_t meshCount = 0;
            for (const MeshData& mesh : sceneData.meshes)
            {
                if (mesh.vertices && mesh.indices &&
                    !mesh.vertices->empty() && !mesh.indices->empty())
                    ++meshCount;
            }

            if (meshCount > m_sceneUniformCapacity)
                GrowSceneUniformBuffer(static_cast<uint32_t>(meshCount));

            m_sceneDraws.clear();
            m_sceneDraws.reserve(meshCount);

            for (const MeshData& mesh : sceneData.meshes)
            {
                if (!mesh.vertices || !mesh.indices ||
                    mesh.vertices->empty() || mesh.indices->empty())
                    continue;

                UniformBufferObject ubo = base;
                ubo.model = mesh.model;
                ubo.normalMatrix = glm::transpose(glm::inverse(mesh.model));
                ubo.color = mesh.color;
                ubo.materialAmbient = glm::vec4(mesh.ambient, 1.0f);
                ubo.materialSpecular = glm::vec4(mesh.specular, mesh.shininess);
                ubo.useTexture = mesh.texturePath.empty() ? 0u : 1u;

                const vk::DeviceSize offset =
                    static_cast<vk::DeviceSize>(m_sceneDraws.size()) * m_sceneUniformStride;
                if (offset + sizeof(UniformBufferObject) > m_uniformBuffer.GetSize())
                    break;

                m_uniformBuffer.UpdateAt(frameIndex, offset, &ubo, sizeof(UniformBufferObject));

                SceneMesh& sceneMesh = GetOrCreateSceneMesh(mesh);
                SceneMaterial& material = GetOrCreateSceneMaterial(mesh);
                const bool transparent = IsTransparentQueue(mesh.renderQueue);

                MeshDrawCommand draw;
                draw.vertexBuffer = &sceneMesh.vertexBuffer;
                draw.indexBuffer = &sceneMesh.indexBuffer;
                draw.descriptorSet = material.descriptorSet.get();
                draw.dynamicOffset = static_cast<uint32_t>(offset);
                draw.transparent = transparent;
                draw.pipeline = GetOrCreateSceneShaderPipelines(mesh.shader, transparent);
                m_sceneDraws.push_back(draw);
            }
        }

        VulkanRenderPipeline::SceneMesh& VulkanRenderPipeline::GetOrCreateSceneMesh(const MeshData& mesh)
        {
            SceneMesh& sceneMesh = m_sceneMeshes[mesh.meshId];
            sceneMesh.lastUsedFrame = m_frameCounter;

            if (sceneMesh.vertexBuffer.IsValid() && sceneMesh.revision == mesh.revision)
                return sceneMesh;

            if (!mesh.vertices || !mesh.indices)
            {
                sceneMesh.vertexBuffer = VertexBuffer();
                sceneMesh.indexBuffer = IndexBuffer();
                sceneMesh.revision = mesh.revision;
                return sceneMesh;
            }

            sceneMesh.vertexBuffer = VertexBuffer(&m_allocator, &m_device, *mesh.vertices);
            sceneMesh.indexBuffer = IndexBuffer(&m_allocator, &m_device, *mesh.indices);
            sceneMesh.revision = mesh.revision;

            return sceneMesh;
        }

        GraphicsPipeline* VulkanRenderPipeline::GetOrCreateSceneShaderPipelines(
            const Utils::ShaderReference& reference,
            bool transparent)
        {
            if (!reference.IsValid() || !m_shaderPack
                || !m_device.GetDevice() || !m_swapChain.GetSwapChain())
            {
                return nullptr;
            }

            if (reference.pack == m_shaderPack.get() && reference.variantHash == 0)
                return nullptr;

            const uint64_t key = reference.GetSortKey();
            auto found = m_sceneShaders.find(key);
            if (found != m_sceneShaders.end())
            {
                found->second.lastUsedFrame = m_frameCounter;
                return transparent
                    ? &found->second.transparentPipeline
                    : &found->second.opaquePipeline;
            }

            const std::optional<Utils::ShaderBlobView> vertexShader =
                reference.pack->GetShader(
                    Utils::ShaderAPI::Vulkan,
                    Utils::ShaderStage::Vertex,
                    reference.variantHash);

            if (!vertexShader
                || vertexShader->size == 0
                || vertexShader->size % sizeof(uint32_t) != 0)
            {
                static bool warnedMissingVariant = false;
                if (!warnedMissingVariant)
                {
                    Utils::Logger::LogWarning("Vulkan", "Shader variant " + std::to_string(reference.variantHash) +
                        " is missing from the Vulkan shader pack; using the default pipeline");
                    warnedMissingVariant = true;
                }
                return nullptr;
            }

            try
            {
                SceneShader sceneShader;
                sceneShader.shader = Shader(
                    &m_device,
                    vertexShader->AsSpirv(),
                    vertexShader->size / sizeof(uint32_t));
                sceneShader.opaquePipeline = GraphicsPipeline(
                    &m_device,
                    &m_swapChain,
                    &sceneShader.shader,
                    **m_uniformDescriptorSetLayout.GetDescriptorSetLayout(),
                    m_depthFormat,
                    false,
                    m_activeColorFormat,
                    GetScenePolygonMode());
                sceneShader.transparentPipeline = GraphicsPipeline(
                    &m_device,
                    &m_swapChain,
                    &sceneShader.shader,
                    **m_uniformDescriptorSetLayout.GetDescriptorSetLayout(),
                    m_depthFormat,
                    true,
                    m_activeColorFormat,
                    GetScenePolygonMode());
                sceneShader.lastUsedFrame = m_frameCounter;

                auto [it, inserted] = m_sceneShaders.emplace(key, std::move(sceneShader));
                (void)inserted;
                return transparent
                    ? &it->second.transparentPipeline
                    : &it->second.opaquePipeline;
            }
            catch (const std::exception& exception)
            {
                Utils::Logger::LogWarning("Vulkan", "Failed to create Vulkan pipeline for shader variant " +
                    std::to_string(reference.variantHash) + ": " + exception.what());
                return nullptr;
            }
        }

        VulkanRenderPipeline::SceneMaterial& VulkanRenderPipeline::GetOrCreateSceneMaterial(const MeshData& mesh)
        {
            auto found = m_sceneMaterials.find(mesh.materialId);
            if (found == m_sceneMaterials.end() && m_sceneMaterials.size() >= kMaxSceneMaterials)
            {
                static bool warned = false;
                if (!warned)
                {
                    Utils::Logger::LogWarning("Vulkan", "Scene uses more than " + std::to_string(kMaxSceneMaterials) +
                        " materials; extra materials use the default texture");
                    warned = true;
                }
                return GetFallbackSceneMaterial();
            }

            SceneMaterial& material = found != m_sceneMaterials.end()
                ? found->second
                : m_sceneMaterials[mesh.materialId];
            material.lastUsedFrame = m_frameCounter;

            if (!material.descriptorSet)
            {
                material.descriptorSet = std::make_unique<UniformDescriptorSet>(
                    &m_device,
                    &m_uniformDescriptorSetLayout,
                    *m_sceneDescriptorPool,
                    MaxFramesInFlight);
                material.descriptorSet->BindBuffer(
                    0, &m_uniformBuffer, 0, 0, sizeof(UniformBufferObject));
                material.textureBound = false;
            }

            if (!material.textureBound || material.texturePath != mesh.texturePath)
            {
                material.texturePath = mesh.texturePath;
                material.texture = GetOrCreateSceneTexture(mesh.texturePath);

                const Texture* texture = material.texture ? material.texture.get() : &m_texture;
                material.descriptorSet->BindTexture(1, texture, &m_sampler);
                material.textureBound = true;
            }
            else if (!material.texture && !mesh.texturePath.empty())
            {
                material.texture = GetOrCreateSceneTexture(mesh.texturePath);
                if (material.texture)
                    material.descriptorSet->BindTexture(1, material.texture.get(), &m_sampler);
            }

            return material;
        }

        VulkanRenderPipeline::SceneMaterial& VulkanRenderPipeline::GetFallbackSceneMaterial()
        {
            SceneMaterial& material = m_fallbackSceneMaterial;
            material.lastUsedFrame = m_frameCounter;

            if (!material.descriptorSet)
            {
                material.descriptorSet = std::make_unique<UniformDescriptorSet>(
                    &m_device,
                    &m_uniformDescriptorSetLayout,
                    *m_sceneDescriptorPool,
                    MaxFramesInFlight);
                material.descriptorSet->BindBuffer(
                    0, &m_uniformBuffer, 0, 0, sizeof(UniformBufferObject));
                material.descriptorSet->BindTexture(1, &m_texture, &m_sampler);
                material.textureBound = true;
            }

            return material;
        }

        std::shared_ptr<Texture> VulkanRenderPipeline::GetOrCreateSceneTexture(const std::string& path)
        {
            if (path.empty())
                return nullptr;

            SceneTexture& entry = m_sceneTextures[path];
            entry.lastUsedFrame = m_frameCounter;

            if (entry.texture)
                return entry.texture;

            if (entry.attempted && m_frameCounter < entry.retryFrame)
                return nullptr;

            entry.attempted = true;

            try
            {
                auto texture = std::make_shared<Texture>(&m_allocator, &m_device, path);
                if (texture->IsValid())
                {
                    entry.texture = std::move(texture);
                    entry.retryFrame = 0;
                    return entry.texture;
                }

                if (!entry.warned)
                {
                    Utils::Logger::LogWarning("Vulkan", "Failed to load texture '" + path + "'");
                    entry.warned = true;
                }
            }
            catch (const std::exception& exception)
            {
                if (!entry.warned)
                {
                    Utils::Logger::LogWarning("Vulkan", "Failed to load texture '" + path + "': " + exception.what());
                    entry.warned = true;
                }
            }

            entry.retryFrame = m_frameCounter + kTextureRetryFrames;
            return nullptr;
        }

        void VulkanRenderPipeline::CreateSceneUniformBuffer(uint32_t capacity)
        {
            m_sceneUniformCapacity = std::max<uint32_t>(capacity, 1);
            m_uniformBuffer = UniformBuffer(UniformBufferCreateInfo{
                &m_allocator,
                &m_device,
                m_sceneUniformStride * m_sceneUniformCapacity,
                vk::BufferUsageFlagBits::eUniformBuffer,
                MaxFramesInFlight
            });

            RebindSceneUniformBuffers();
        }

        void VulkanRenderPipeline::GrowSceneUniformBuffer(uint32_t requiredCapacity)
        {
            if (requiredCapacity <= m_sceneUniformCapacity)
                return;

            if (m_device.GetDevice())
                m_device.GetDevice()->waitIdle();

            const uint32_t newCapacity =
                std::max(requiredCapacity, m_sceneUniformCapacity * 2);
            CreateSceneUniformBuffer(newCapacity);
        }

        void VulkanRenderPipeline::RebindSceneUniformBuffers()
        {
            if (!m_uniformBuffer.IsValid())
                return;

            for (auto& [id, material] : m_sceneMaterials)
            {
                (void)id;
                if (material.descriptorSet)
                {
                    material.descriptorSet->BindBuffer(
                        0, &m_uniformBuffer, 0, 0, sizeof(UniformBufferObject));
                }
            }

            if (m_fallbackSceneMaterial.descriptorSet)
            {
                m_fallbackSceneMaterial.descriptorSet->BindBuffer(
                    0, &m_uniformBuffer, 0, 0, sizeof(UniformBufferObject));
            }
        }

        void VulkanRenderPipeline::EvictUnusedSceneResources()
        {
            const auto expired = [this](uint64_t lastUsedFrame)
            {
                return lastUsedFrame != 0 && m_frameCounter > lastUsedFrame &&
                       m_frameCounter - lastUsedFrame > kGpuCacheGraceFrames;
            };

            const auto hasExpired = [&expired](const auto& resources)
            {
                return std::any_of(resources.begin(), resources.end(),
                    [&expired](const auto& entry)
                    {
                        return expired(entry.second.lastUsedFrame);
                    });
            };

            if (hasExpired(m_sceneMeshes) || hasExpired(m_sceneMaterials) ||
                hasExpired(m_sceneTextures) || hasExpired(m_sceneShaders))
            {
                if (m_device.GetDevice())
                    m_device.GetDevice()->waitIdle();
            }

            for (auto it = m_sceneMeshes.begin(); it != m_sceneMeshes.end();)
            {
                if (expired(it->second.lastUsedFrame))
                    it = m_sceneMeshes.erase(it);
                else
                    ++it;
            }

            for (auto it = m_sceneMaterials.begin(); it != m_sceneMaterials.end();)
            {
                if (expired(it->second.lastUsedFrame))
                    it = m_sceneMaterials.erase(it);
                else
                    ++it;
            }

            for (auto it = m_sceneTextures.begin(); it != m_sceneTextures.end();)
            {
                if (expired(it->second.lastUsedFrame))
                    it = m_sceneTextures.erase(it);
                else
                    ++it;
            }

            for (auto it = m_sceneShaders.begin(); it != m_sceneShaders.end();)
            {
                if (expired(it->second.lastUsedFrame))
                    it = m_sceneShaders.erase(it);
                else
                    ++it;
            }
        }

        void VulkanRenderPipeline::Draw()
        {
            if (!m_device.GetDevice() || !m_swapChain.GetSwapChain() || m_commandBuffers.GetFrameCount() == 0)
                return;

#ifdef SINGULARITY_ENABLE_DEBUG
            RefreshWireframePipelines();
#endif

            if (m_window)
            {
                uint32_t width = 0;
                uint32_t height = 0;
                m_window->GetPixelSize(width, height);
                if (width == 0 || height == 0)
                    return;
            }

            BeginFrameStatistics();

            RenderTarget* target = GetRenderTarget();
            if (target)
            {
                RenderTargetVulkanContext targetContext;
                targetContext.device = &m_device;
                targetContext.allocator = &m_allocator;
                targetContext.physicalDevice = m_physicalDevice.GetDevice();
                targetContext.depthFormat = static_cast<uint64_t>(m_depthFormat);
                if (!target->EnsureVulkanCreated(targetContext))
                    target = nullptr;
            }

            const vk::Format desiredColorFormat = target
                ? static_cast<vk::Format>(target->GetVulkanHandles().colorFormat)
                : m_swapChain.GetSurfaceFormat().format;

            if (desiredColorFormat != m_activeColorFormat)
            {
                if (m_device.GetDevice())
                    m_device.GetDevice()->waitIdle();
                m_sceneShaders.clear();
                m_activeColorFormat = desiredColorFormat;
            }

            if (m_targetGraphicsPipeline.IsValid() &&
                (!target || desiredColorFormat != m_targetColorFormat))
            {
                if (m_device.GetDevice())
                    m_device.GetDevice()->waitIdle();
                m_targetGraphicsPipeline = GraphicsPipeline();
                m_targetTransparentPipeline = GraphicsPipeline();
            }
            m_targetColorFormat = target ? desiredColorFormat : vk::Format::eUndefined;

            if (target && !m_targetGraphicsPipeline.IsValid())
            {
                const vk::Format targetDepthFormat =
                    target->HasDepth() ? m_depthFormat : vk::Format::eUndefined;
                m_targetGraphicsPipeline = GraphicsPipeline(
                    &m_device,
                    &m_swapChain,
                    &m_shader,
                    **m_uniformDescriptorSetLayout.GetDescriptorSetLayout(),
                    targetDepthFormat,
                    false,
                    desiredColorFormat,
                    GetScenePolygonMode());
                m_targetTransparentPipeline = GraphicsPipeline(
                    &m_device,
                    &m_swapChain,
                    &m_shader,
                    **m_uniformDescriptorSetLayout.GetDescriptorSetLayout(),
                    targetDepthFormat,
                    true,
                    desiredColorFormat,
                    GetScenePolygonMode());
            }

            vk::raii::Device* device = m_device.GetDevice();
            const uint64_t timeout = std::numeric_limits<uint64_t>::max();
            const uint32_t frameIndex = m_currentFrame;

            const vk::Result fenceResult = device->waitForFences(
                **m_syncObjects.GetInFlightFence(frameIndex), vk::True, timeout);
            if (fenceResult != vk::Result::eSuccess)
                throw std::runtime_error("Failed to wait for the previous frame!");

            auto [acquireResult, imageIndex] = m_swapChain.GetSwapChain()->acquireNextImage(
                timeout, **m_syncObjects.GetImageAvailableSemaphore(frameIndex), nullptr);

            if (acquireResult == vk::Result::eErrorOutOfDateKHR)
            {
                RefreshSwapChain();
                return;
            }
            if (acquireResult == vk::Result::eTimeout || acquireResult == vk::Result::eNotReady)
                return;
            if (acquireResult != vk::Result::eSuccess && acquireResult != vk::Result::eSuboptimalKHR)
                throw std::runtime_error("Failed to acquire a swap chain image!");

            const vk::Fence imageFence = m_syncObjects.GetImageInFlight(imageIndex);
            if (imageFence)
            {
                const vk::Result imageFenceResult = device->waitForFences(imageFence, vk::True, timeout);
                if (imageFenceResult != vk::Result::eSuccess)
                    throw std::runtime_error("Failed to wait for the swap chain image to become free!");
            }
            m_syncObjects.SetImageInFlight(imageIndex, **m_syncObjects.GetInFlightFence(frameIndex));

            device->resetFences(**m_syncObjects.GetInFlightFence(frameIndex));

            m_sceneDraws.clear();
            ++m_frameCounter;

            if (Scene::Scene* scene = GetRenderScene())
            {
                const vk::Extent2D extent = target
                    ? vk::Extent2D(target->GetWidth(), target->GetHeight())
                    : m_swapChain.GetExtent();
                const float aspect = extent.height > 0
                    ? static_cast<float>(extent.width) / static_cast<float>(extent.height)
                    : 1.0f;

                CollectSceneDrawData(scene, aspect, m_sceneData, GetRenderCamera());
                if (m_sceneData.hasCamera && !m_sceneData.meshes.empty())
                    UpdateSceneUniformBuffers(frameIndex, m_sceneData, extent);
            }

            OverlayCallback overlay;
#ifdef SINGULARITY_ENABLE_DEBUG
            if (m_debug)
            {
                m_debug->Frame();
                overlay = [this](vk::CommandBuffer commandBuffer)
                {
                    m_debug->RenderVulkan(static_cast<VkCommandBuffer>(commandBuffer));
                };
            }
#endif

            if (target)
            {
                const RenderTargetVulkanHandles handles = target->GetVulkanHandles();

                OffscreenTargetInfo offscreen;
                offscreen.colorImage = static_cast<vk::Image>(
                    reinterpret_cast<VkImage>(handles.colorImage));
                offscreen.colorView = static_cast<vk::ImageView>(
                    reinterpret_cast<VkImageView>(handles.colorImageView));
                if (handles.depthImageView)
                {
                    offscreen.depthView = static_cast<vk::ImageView>(
                        reinterpret_cast<VkImageView>(handles.depthImageView));
                    offscreen.depthImage = static_cast<vk::Image>(
                        reinterpret_cast<VkImage>(handles.depthImage));
                }
                offscreen.extent = vk::Extent2D(handles.width, handles.height);
                offscreen.colorLayout =
                    static_cast<vk::ImageLayout>(target->GetVulkanColorLayout());
                offscreen.opaquePipeline = &m_targetGraphicsPipeline;
                offscreen.transparentPipeline = &m_targetTransparentPipeline;

                m_commandBuffers.Record(imageIndex, frameIndex, m_sceneDraws, &offscreen, overlay);
                target->SetVulkanColorLayout(
                    static_cast<uint64_t>(vk::ImageLayout::eShaderReadOnlyOptimal));
            }
            else
            {
                m_commandBuffers.Record(imageIndex, frameIndex, m_sceneDraws, nullptr, overlay);
            }

            const vk::raii::CommandBuffer& commandBuffer = *m_commandBuffers.GetCommandBuffer(frameIndex);
            vk::PipelineStageFlags waitDestinationStageMask(
                vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eTransfer);

            vk::SubmitInfo submitInfo;
            submitInfo.waitSemaphoreCount = 1;
            submitInfo.pWaitSemaphores = &**m_syncObjects.GetImageAvailableSemaphore(frameIndex);
            submitInfo.pWaitDstStageMask = &waitDestinationStageMask;
            submitInfo.commandBufferCount = 1;
            submitInfo.pCommandBuffers = &*commandBuffer;
            submitInfo.signalSemaphoreCount = 1;
            submitInfo.pSignalSemaphores = &**m_syncObjects.GetRenderFinishedSemaphore(imageIndex);
            m_device.GetGraphicsQueue()->submit(submitInfo, **m_syncObjects.GetInFlightFence(frameIndex));

            const vk::raii::SwapchainKHR& swapChain = *m_swapChain.GetSwapChain();
            vk::PresentInfoKHR presentInfo;
            presentInfo.waitSemaphoreCount = 1;
            presentInfo.pWaitSemaphores = &**m_syncObjects.GetRenderFinishedSemaphore(imageIndex);
            presentInfo.swapchainCount = 1;
            presentInfo.pSwapchains = &*swapChain;
            presentInfo.pImageIndices = &imageIndex;
            presentInfo.pResults = nullptr;

            const vk::Result presentResult = m_device.GetPresentQueue()->presentKHR(presentInfo);
            if (presentResult != vk::Result::eSuccess &&
                presentResult != vk::Result::eSuboptimalKHR &&
                presentResult != vk::Result::eErrorOutOfDateKHR)
                throw std::runtime_error("Failed to present a swap chain image!");

            if (presentResult == vk::Result::eSuboptimalKHR ||
                presentResult == vk::Result::eErrorOutOfDateKHR ||
                (m_window && m_window->HasPendingFramebufferResize()))
                RefreshSwapChain();

            EvictUnusedSceneResources();

            const vk::Extent2D statisticsExtent = target
                ? vk::Extent2D(target->GetWidth(), target->GetHeight())
                : m_swapChain.GetExtent();
            m_statistics.width = statisticsExtent.width;
            m_statistics.height = statisticsExtent.height;
            m_statistics.drawCalls = static_cast<std::uint32_t>(m_sceneDraws.size());
            m_statistics.meshes = static_cast<std::uint32_t>(m_sceneMeshes.size());
            m_statistics.textures = static_cast<std::uint32_t>(m_sceneTextures.size());
            m_statistics.shaders = static_cast<std::uint32_t>(m_sceneShaders.size());
            m_statistics.vertices = 0;
            m_statistics.indices = 0;
            for (const MeshData& mesh : m_sceneData.meshes)
            {
                if (!mesh.vertices || !mesh.indices)
                    continue;
                m_statistics.vertices += mesh.vertices->size();
                m_statistics.indices += mesh.indices->size();
            }

            EndFrameStatistics();

            m_currentFrame = (m_currentFrame + 1) % MaxFramesInFlight;
        }

        void VulkanRenderPipeline::Destroy()
        {
            if (m_device.GetDevice())
                m_device.GetDevice()->waitIdle();

            if (m_renderTarget)
                m_renderTarget->Destroy();

            m_sceneDraws.clear();
            m_sceneMaterials.clear();
            m_fallbackSceneMaterial = SceneMaterial();
            m_sceneMeshes.clear();
            m_sceneTextures.clear();
            m_sceneShaders.clear();
            m_shaderPack.reset();
            m_uniformBuffer = UniformBuffer();
            m_transparentPipeline = GraphicsPipeline();
            m_graphicsPipeline = GraphicsPipeline();
            m_targetGraphicsPipeline = GraphicsPipeline();
            m_targetTransparentPipeline = GraphicsPipeline();
            m_activeColorFormat = vk::Format::eUndefined;
            m_targetColorFormat = vk::Format::eUndefined;
            m_commandBuffers = CommandBuffer();
            m_texture = Texture();
            m_sampler = Sampler();
            m_depthBuffers.clear();
            m_sceneDescriptorPool = nullptr;

            RenderPipeline::Destroy();
        }
    }
}