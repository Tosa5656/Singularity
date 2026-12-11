#pragma once

#ifndef SINGULARITY_ENABLE_OPENGL
#error "OpenGL not enabled in CMake!"
#endif

#include "../render.h"
#include "../scene_render.h"
#include "../shader_reference.h"
#include "../vertices.h"
#include "indices.h"
#include "uniforms.h"
#include "texture.h"
#include <singularitylib_export.h>
#include <glad/gl.h>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <iostream>
#include "shaders.h"
#include "../uniforms.h"

namespace Singularity
{
    struct ApplicationProperties;

    namespace Utils
    {
        class ShaderPackReader;
    }

    namespace OpenGL
    {
        class SINGULARITY_EXPORT OpenGLRenderPipeline : public Singularity::RenderPipeline
        {
        public:
            OpenGLRenderPipeline();
            ~OpenGLRenderPipeline();

            void Init(ApplicationProperties* application_properties, Window* window) override;
            void Draw() override;
            void Destroy() override;

#ifdef SINGULARITY_ENABLE_DEBUG
            bool InitDebug(Debug& debug) override;
            void ShutdownDebug(Debug& debug) override;
            void NewDebugFrame(Debug& debug) override;
            bool ReloadTexture(const std::string& path) override;
            bool ReloadShaderPack() override;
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

            struct SceneTexture
            {
                Texture texture;
                bool valid = false;
                bool warned = false;
                uint64_t lastUsedFrame = 0;
                uint64_t retryFrame = 0;
            };

            void DrawScene(const SceneDrawData& sceneData);
            SceneMesh& GetOrCreateSceneMesh(const MeshData& mesh);
            Texture& GetOrCreateTexture(const std::string& path);
            Shader* GetOrCreateShader(const Utils::ShaderReference& reference);
            void EvictUnusedResources();

            void* m_context = nullptr;
            UniformBuffer m_uniformBuffer;
            Texture m_texture;
            Sampler m_sampler;
            std::unique_ptr<Utils::ShaderPackReader> m_shaderPack;
            std::unordered_map<uint64_t, std::shared_ptr<Shader>> m_shaders;
            SceneDrawData m_sceneData;
            std::unordered_map<uint32_t, SceneMesh> m_sceneMeshes;
            std::unordered_map<std::string, SceneTexture> m_sceneTextures;
            uint64_t m_frameCounter = 0;
        };
    }
}