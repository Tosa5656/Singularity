#pragma once
#include "shader.h"

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <volk.h>

#include "../render.h"
#include "../scene_render.h"
#include "../shader_reference.h"
#include "instance.h"
#include "surface.h"
#include "devices.h"
#include "swapchain.h"
#include "depth_buffer.h"
#include "graphics_pipeline.h"
#include "buffer.h"
#include "command_buffer.h"
#include "../vertices.h"
#include "indices.h"
#include "../uniforms.h"
#include "uniforms.h"
#include "texture.h"
#include "sync.h"
#include <singularitylib_export.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <vulkan/vulkan_raii.hpp>
#include <iostream>

namespace Singularity
{
    struct ApplicationProperties;

    namespace Utils
    {
        class ShaderPackReader;
    }

    namespace Vulkan
    {
        class SINGULARITY_EXPORT VulkanRenderPipeline : public Singularity::RenderPipeline
        {
        public:
            VulkanRenderPipeline();
            ~VulkanRenderPipeline();

            static void LoadLibrary();
            static std::unique_ptr<Instance> CreateInstance(const ApplicationProperties& application_properties);

            void SetInstance(Instance* instance) { m_instance = instance; }
            Instance* GetInstance() const { return m_instance; }

            void Init(ApplicationProperties* application_properties, Window* window) override;
            void Draw() override;
            void Destroy() override;

#ifdef SINGULARITY_ENABLE_DEBUG
            bool InitDebug(Debug& debug) override;
            void ShutdownDebug(Debug& debug) override;
            void NewDebugFrame(Debug& debug) override;
            bool ReloadTexture(const std::string& path) override;
            bool ReloadShaderPack() override;
            void WaitDebugIdle() override;
            void SetWireframe(bool enabled) override;
            bool IsWireframe() override;
#endif

        private:
            struct SceneMesh
            {
                VertexBuffer vertexBuffer;
                IndexBuffer indexBuffer;
                uint64_t revision = 0;
                uint64_t lastUsedFrame = 0;
            };

            struct SceneMaterial
            {
                std::string texturePath;
                std::shared_ptr<Texture> texture;
                bool textureBound = false;
                std::unique_ptr<UniformDescriptorSet> descriptorSet;
                uint64_t lastUsedFrame = 0;
            };

            struct SceneTexture
            {
                std::shared_ptr<Texture> texture;
                bool attempted = false;
                bool warned = false;
                uint64_t lastUsedFrame = 0;
                uint64_t retryFrame = 0;
            };

            struct SceneShader
            {
                Shader shader;
                GraphicsPipeline opaquePipeline;
                GraphicsPipeline transparentPipeline;
                uint64_t lastUsedFrame = 0;
            };

            void RefreshSwapChain();
            vk::PolygonMode GetScenePolygonMode() const;
#ifdef SINGULARITY_ENABLE_DEBUG
            void RefreshWireframePipelines();
            bool m_appliedWireframe = false;
#endif
            void UpdateSceneUniformBuffers(uint32_t frameIndex,
                                           const SceneDrawData& sceneData,
                                           const vk::Extent2D& extent);
            SceneMesh& GetOrCreateSceneMesh(const MeshData& mesh);
            SceneMaterial& GetOrCreateSceneMaterial(const MeshData& mesh);
            SceneMaterial& GetFallbackSceneMaterial();
            GraphicsPipeline* GetOrCreateSceneShaderPipelines(
                const Utils::ShaderReference& reference,
                bool transparent);
            std::shared_ptr<Texture> GetOrCreateSceneTexture(const std::string& path);
            void CreateSceneUniformBuffer(uint32_t capacity);
            void GrowSceneUniformBuffer(uint32_t requiredCapacity);
            void RebindSceneUniformBuffers();
            void EvictUnusedSceneResources();

            Instance* m_instance = nullptr;
            Surface m_surface;
            PhysicalDevice m_physicalDevice;
            Device m_device;
            Allocator m_allocator;
            UniformDescriptorSetLayout m_uniformDescriptorSetLayout;
            vk::raii::DescriptorPool m_sceneDescriptorPool = nullptr;
            SwapChain m_swapChain;
            std::vector<DepthBuffer> m_depthBuffers;
            vk::Format m_depthFormat = vk::Format::eUndefined;
            std::unique_ptr<Utils::ShaderPackReader> m_shaderPack;
            Shader m_shader;
            UniformBuffer m_uniformBuffer;
            Texture m_texture;
            Sampler m_sampler;
            GraphicsPipeline m_graphicsPipeline;
            GraphicsPipeline m_transparentPipeline;
            GraphicsPipeline m_targetGraphicsPipeline;
            GraphicsPipeline m_targetTransparentPipeline;
            vk::Format m_activeColorFormat = vk::Format::eUndefined;
            vk::Format m_targetColorFormat = vk::Format::eUndefined;
            CommandBuffer m_commandBuffers;
            SyncObjects m_syncObjects;
            SceneDrawData m_sceneData;
            std::unordered_map<uint32_t, SceneMesh> m_sceneMeshes;
            std::unordered_map<uint32_t, SceneMaterial> m_sceneMaterials;
            std::unordered_map<std::string, SceneTexture> m_sceneTextures;
            std::unordered_map<uint64_t, SceneShader> m_sceneShaders;
            SceneMaterial m_fallbackSceneMaterial;
            std::vector<MeshDrawCommand> m_sceneDraws;
            vk::DeviceSize m_sceneUniformStride = 0;
            uint32_t m_sceneUniformCapacity = 0;
            uint64_t m_frameCounter = 0;
            uint32_t m_currentFrame = 0;
        };
    }
}