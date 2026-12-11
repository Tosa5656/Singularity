#include "singularity/graphics/opengl/opengl.h"
#include "singularity/graphics/window.h"
#include "singularity/graphics/vertices.h"
#ifdef SINGULARITY_ENABLE_DEBUG
#include "singularity/debug/debug.h"
#endif
#include "singularity/utils/resources.h"
#include "singularity/utils/logger.h"
#include <SDL3/SDL.h>
#ifdef SINGULARITY_ENABLE_DEBUG
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>
#endif
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

namespace Singularity
{
    namespace OpenGL
    {
        namespace
        {
            constexpr uint64_t kGpuCacheGraceFrames = 120;
            constexpr uint64_t kTextureRetryFrames = 120;

            std::string ShaderText(const Utils::ShaderBlobView& view)
            {
                if (!view.data || view.size == 0)
                    return {};

                return std::string(view.AsGLSL(), view.size - 1);
            }
        }

        OpenGLRenderPipeline::OpenGLRenderPipeline() {}

        OpenGLRenderPipeline::~OpenGLRenderPipeline()
        {
            Destroy();
        }

        void OpenGLRenderPipeline::Init(ApplicationProperties* application_properties, Window* window)
        {
            RenderPipeline::Init(application_properties, window);

            SDL_Window* sdlWindow = static_cast<SDL_Window*>(window->GetBackendHandle());

            SDL_GLContext context = SDL_GL_CreateContext(sdlWindow);
            if (!context)
                throw std::runtime_error(std::string("Failed to created OpenGL context with SDL: ") + SDL_GetError());

            m_context = context;

            if (!SDL_GL_MakeCurrent(sdlWindow, context))
            {
                std::string error = SDL_GetError();
                SDL_GL_DestroyContext(context);
                m_context = nullptr;
                throw std::runtime_error(std::string("Failed to make OpenGL context with SDL: ") + error);
            }

            int version = gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress));
            if (!version)
            {
                SDL_GL_DestroyContext(context);
                m_context = nullptr;
                throw std::runtime_error("Failed to initialize GLAD!");
            }

            Utils::Logger::LogInfo("OpenGL", "Loaded OpenGL v" + std::to_string(GLAD_VERSION_MAJOR(version)) + "." + std::to_string(GLAD_VERSION_MINOR(version)));
            SDL_GL_SetSwapInterval(1);

            int srgbCapable = 0;
            if (SDL_GL_GetAttribute(SDL_GL_FRAMEBUFFER_SRGB_CAPABLE, &srgbCapable) && !srgbCapable)
                Utils::Logger::LogWarning("OpenGL", "OpenGL default framebuffer is not sRGB-capable");

            int depthBits = 0;
            if (SDL_GL_GetAttribute(SDL_GL_DEPTH_SIZE, &depthBits))
                Utils::Logger::LogInfo("OpenGL", "Created OpenGL depth buffer with " + std::to_string(depthBits) + " bit(s)");

            glEnable(GL_FRAMEBUFFER_SRGB);
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LESS);
            glDepthMask(GL_TRUE);
            glEnable(GL_CULL_FACE);
            glCullFace(GL_BACK);
            glFrontFace(GL_CCW);

            m_shaderPack = std::make_unique<Utils::ShaderPackReader>(
                Utils::ResourceManager::LoadShaderPack("shaders/shaders.spk"));

            m_uniformBuffer = UniformBuffer(UniformBuffer::CreateInfo{
                0,
                static_cast<GLsizeiptr>(sizeof(UniformBufferObject)),
                GL_DYNAMIC_DRAW
            });

            if (!GetOrCreateShader(Utils::ShaderReference{}))
                throw std::runtime_error("OpenGL shaders are missing from shaders/shaders.spk");

            m_texture = Texture(CreateWhiteTextureData());
            m_sampler = Sampler(Singularity::SamplerCreateInfo{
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
        }

#ifdef SINGULARITY_ENABLE_DEBUG
        bool OpenGLRenderPipeline::InitDebug(Debug& debug)
        {
            if (!m_context || !m_window)
                return false;

            SDL_Window* sdlWindow = static_cast<SDL_Window*>(m_window->GetBackendHandle());
            if (!SDL_GL_MakeCurrent(sdlWindow, static_cast<SDL_GLContext>(m_context)))
                return false;

            if (!ImGui_ImplSDL3_InitForOpenGL(sdlWindow, m_context))
                return false;

            if (!ImGui_ImplOpenGL3_Init("#version 460"))
            {
                ImGui_ImplSDL3_Shutdown();
                return false;
            }

            m_debug = &debug;
            return true;
        }

        void OpenGLRenderPipeline::ShutdownDebug(Debug& debug)
        {
            (void)debug;

            if (m_context && m_window)
            {
                SDL_Window* sdlWindow = static_cast<SDL_Window*>(m_window->GetBackendHandle());
                SDL_GL_MakeCurrent(sdlWindow, static_cast<SDL_GLContext>(m_context));
            }

            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplSDL3_Shutdown();
            m_debug = nullptr;
        }

        void OpenGLRenderPipeline::NewDebugFrame(Debug& debug)
        {
            (void)debug;
            ImGui_ImplOpenGL3_NewFrame();
        }

        bool OpenGLRenderPipeline::ReloadTexture(const std::string& path)
        {
            if (path.empty())
                return false;

            m_sceneTextures.erase(path);
            return true;
        }

        bool OpenGLRenderPipeline::ReloadShaderPack()
        {
            if (!m_shaderPack)
                return false;

            Shader::Unbind();

            try
            {
                if (!m_shaderPack->LoadFromFile("shaders/shaders.spk"))
                {
                    Utils::Logger::LogWarning("OpenGL", "Failed to reload shaders/shaders.spk");
                    return false;
                }
            }
            catch (const std::exception& exception)
            {
                Utils::Logger::LogWarning("OpenGL",
                    "Failed to reload shaders/shaders.spk: " + std::string(exception.what()));
                return false;
            }

            m_shaders.clear();
            return true;
        }

        void OpenGLRenderPipeline::SetWireframe(bool enabled)
        {
            m_wireframe = enabled;
        }

        bool OpenGLRenderPipeline::IsWireframe()
        {
            return m_wireframe;
        }
#endif

        void OpenGLRenderPipeline::Draw()
        {
            if (!m_context || !m_window)
                return;

            SDL_Window* sdlWindow = static_cast<SDL_Window*>(m_window->GetBackendHandle());

            if (!SDL_GL_MakeCurrent(sdlWindow, static_cast<SDL_GLContext>(m_context)))
            {
                std::string error = SDL_GetError();
                throw std::runtime_error(std::string("Failed to make OpenGL context with SDL: ") + error);
            }

            ++m_frameCounter;
            BeginFrameStatistics();

            int drawableWidth = 0;
            int drawableHeight = 0;
            SDL_GetWindowSizeInPixels(sdlWindow, &drawableWidth, &drawableHeight);

            RenderTarget* target = GetRenderTarget();
            if (target && !target->EnsureOpenGLCreated())
                target = nullptr;

            const uint32_t renderWidth =
                target ? target->GetWidth() : static_cast<uint32_t>(drawableWidth);
            const uint32_t renderHeight =
                target ? target->GetHeight() : static_cast<uint32_t>(drawableHeight);

            m_statistics.width = renderWidth;
            m_statistics.height = renderHeight;
            m_statistics.drawCalls = 0;
            m_statistics.vertices = 0;
            m_statistics.indices = 0;

            if (target)
                target->Bind();

            glClearColor(0.15f, 0.2f, 0.3f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            if (renderWidth > 0 && renderHeight > 0)
                glViewport(
                    0, 0, static_cast<GLsizei>(renderWidth), static_cast<GLsizei>(renderHeight));

#ifdef SINGULARITY_ENABLE_DEBUG
            if (m_wireframe)
                glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            else
                glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
#endif

            const float aspect = (renderWidth > 0 && renderHeight > 0)
                ? static_cast<float>(renderWidth) / static_cast<float>(renderHeight)
                : 1.0f;

#ifdef SINGULARITY_ENABLE_DEBUG
            if (m_debug)
                m_debug->Frame();
#endif

            Scene::Scene* scene = GetRenderScene();
            if (scene)
            {
                CollectSceneDrawData(scene, aspect, m_sceneData, GetRenderCamera());
                if (m_sceneData.hasCamera && !m_sceneData.meshes.empty())
                    DrawScene(m_sceneData);
            }

            if (target)
            {
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
                glBlitFramebuffer(
                    0, 0, static_cast<GLint>(renderWidth), static_cast<GLint>(renderHeight),
                    0, 0, drawableWidth, drawableHeight,
                    GL_COLOR_BUFFER_BIT, GL_LINEAR);
                target->Unbind();
                if (drawableWidth > 0 && drawableHeight > 0)
                    glViewport(0, 0, drawableWidth, drawableHeight);
            }

#ifdef SINGULARITY_ENABLE_DEBUG
            if (m_debug)
                m_debug->RenderOpenGL();
#endif

            m_statistics.meshes = static_cast<uint32_t>(m_sceneMeshes.size());
            m_statistics.textures = static_cast<uint32_t>(m_sceneTextures.size());
            m_statistics.shaders = static_cast<uint32_t>(m_shaders.size());
            EndFrameStatistics();

            SDL_GL_SwapWindow(sdlWindow);
        }

        void OpenGLRenderPipeline::DrawScene(const SceneDrawData& sceneData)
        {
            UniformBufferObject ubo{};
            ubo.view = sceneData.view;
            ubo.projection = sceneData.projection;
            ubo.viewPosition = glm::vec4(sceneData.cameraPosition, 1.0f);
            FillLightData(ubo, sceneData.lights);

            m_uniformBuffer.Bind();
            Shader* currentShader = nullptr;

            bool blending = false;
            glDisable(GL_BLEND);
            glDepthMask(GL_TRUE);

            for (const MeshData& mesh : sceneData.meshes)
            {
                if (!mesh.vertices || !mesh.indices ||
                    mesh.vertices->empty() || mesh.indices->empty())
                    continue;

                Shader* shader = GetOrCreateShader(mesh.shader);
                if (!shader)
                    continue;

                if (shader != currentShader)
                {
                    shader->Bind();
                    currentShader = shader;
                }

                const bool transparent = IsTransparentQueue(mesh.renderQueue);
                if (transparent != blending)
                {
                    blending = transparent;
                    if (transparent)
                    {
                        glEnable(GL_BLEND);
                        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                        glDepthMask(GL_FALSE);
                    }
                    else
                    {
                        glDisable(GL_BLEND);
                        glDepthMask(GL_TRUE);
                    }
                }

                ubo.model = mesh.model;
                ubo.normalMatrix = glm::transpose(glm::inverse(mesh.model));
                ubo.color = mesh.color;
                ubo.materialAmbient = glm::vec4(mesh.ambient, 1.0f);
                ubo.materialSpecular = glm::vec4(mesh.specular, mesh.shininess);
                ubo.useTexture = mesh.texturePath.empty() ? 0u : 1u;
                m_uniformBuffer.Update(ubo);

                Texture& texture = GetOrCreateTexture(mesh.texturePath);
                texture.Bind(1, m_sampler);

                SceneMesh& sceneMesh = GetOrCreateSceneMesh(mesh);
                sceneMesh.vertexBuffer.BindVertexArray();
                glDrawElements(GL_TRIANGLES, sceneMesh.indexBuffer.GetIndicesCount(), GL_UNSIGNED_INT, nullptr);

                ++m_statistics.drawCalls;
                m_statistics.vertices += mesh.vertices->size();
                m_statistics.indices += mesh.indices->size();
            }

            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);

            VertexBuffer::UnbindVertexArray();
            Texture::Unbind(1, m_texture.GetTarget());
            Sampler::Unbind(1);
            Shader::Unbind();

            EvictUnusedResources();
        }

        Shader* OpenGLRenderPipeline::GetOrCreateShader(const Utils::ShaderReference& reference)
        {
            const uint64_t key =
                (reference.pack && reference.pack == m_shaderPack.get()
                    && reference.variantHash == 0)
                    ? 0
                    : reference.GetSortKey();

            const auto existing = m_shaders.find(key);
            if (existing != m_shaders.end())
                return existing->second.get();

            if (!m_shaderPack)
                return nullptr;

            const Utils::ShaderPackReader* pack =
                reference.pack ? reference.pack : m_shaderPack.get();
            const uint32_t variant = reference.pack ? reference.variantHash : 0;

            std::optional<Utils::ShaderBlobView> vertexShader =
                pack->GetShader(Utils::ShaderAPI::OpenGL, Utils::ShaderStage::Vertex, variant);
            std::optional<Utils::ShaderBlobView> fragmentShader =
                pack->GetShader(Utils::ShaderAPI::OpenGL, Utils::ShaderStage::Fragment, variant);

            uint64_t effectiveKey = key;
            if (!vertexShader || !fragmentShader)
            {
                if (key == 0)
                {
                    Utils::Logger::LogWarning("OpenGL", "Default OpenGL shaders are missing from the shader pack");
                    return nullptr;
                }

                effectiveKey = 0;
                const auto fallback = m_shaders.find(0);
                if (fallback != m_shaders.end())
                {
                    m_shaders.emplace(key, fallback->second);
                    return fallback->second.get();
                }

                vertexShader = m_shaderPack->GetShader(
                    Utils::ShaderAPI::OpenGL, Utils::ShaderStage::Vertex, 0);
                fragmentShader = m_shaderPack->GetShader(
                    Utils::ShaderAPI::OpenGL, Utils::ShaderStage::Fragment, 0);
                if (!vertexShader || !fragmentShader)
                {
                    Utils::Logger::LogWarning("OpenGL", "Default OpenGL shaders are missing from the shader pack");
                    return nullptr;
                }
            }

            try
            {
                auto shader = std::make_shared<Shader>(ShaderSources{
                    ShaderText(*vertexShader),
                    ShaderText(*fragmentShader)
                });
                m_uniformBuffer.BindToShader(shader->GetShaderProgramID());

                Shader* result = shader.get();
                m_shaders.emplace(effectiveKey, shader);
                if (effectiveKey != key)
                    m_shaders.emplace(key, std::move(shader));
                return result;
            }
            catch (const std::exception& exception)
            {
                Utils::Logger::LogWarning("OpenGL", "Failed to create OpenGL shader variant " +
                    std::to_string(variant) + ": " + exception.what());
                return nullptr;
            }
        }

        OpenGLRenderPipeline::SceneMesh& OpenGLRenderPipeline::GetOrCreateSceneMesh(const MeshData& mesh)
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

            sceneMesh.vertexBuffer = VertexBuffer(*mesh.vertices);
            sceneMesh.indexBuffer = IndexBuffer(*mesh.indices);
            sceneMesh.revision = mesh.revision;

            sceneMesh.vertexBuffer.BindVertexArray();
            sceneMesh.indexBuffer.Bind();
            VertexBuffer::UnbindVertexArray();

            return sceneMesh;
        }

        Texture& OpenGLRenderPipeline::GetOrCreateTexture(const std::string& path)
        {
            if (path.empty())
                return m_texture;

            const auto attemptLoad = [this, &path](SceneTexture& entry)
            {
                try
                {
                    Texture texture(path);
                    if (texture.IsValid())
                    {
                        entry.texture = std::move(texture);
                        entry.valid = true;
                        entry.retryFrame = 0;
                        return;
                    }

                    if (!entry.warned)
                    {
                        Utils::Logger::LogWarning("OpenGL", "Failed to load texture '" + path + "'");
                        entry.warned = true;
                    }
                }
                catch (const std::exception& exception)
                {
                    if (!entry.warned)
                    {
                        Utils::Logger::LogWarning("OpenGL", "Failed to load texture '" + path + "': " + exception.what());
                        entry.warned = true;
                    }
                }

                entry.valid = false;
                entry.retryFrame = m_frameCounter + kTextureRetryFrames;
            };

            auto found = m_sceneTextures.find(path);
            if (found != m_sceneTextures.end())
            {
                SceneTexture& entry = found->second;
                entry.lastUsedFrame = m_frameCounter;

                if (!entry.valid && m_frameCounter >= entry.retryFrame)
                    attemptLoad(entry);

                return entry.valid ? entry.texture : m_texture;
            }

            SceneTexture entry;
            entry.lastUsedFrame = m_frameCounter;
            attemptLoad(entry);

            auto [it, inserted] = m_sceneTextures.emplace(path, std::move(entry));
            (void)inserted;
            return it->second.valid ? it->second.texture : m_texture;
        }

        void OpenGLRenderPipeline::EvictUnusedResources()
        {
            const auto expired = [this](uint64_t lastUsedFrame)
            {
                return lastUsedFrame != 0 && m_frameCounter > lastUsedFrame &&
                       m_frameCounter - lastUsedFrame > kGpuCacheGraceFrames;
            };

            for (auto it = m_sceneMeshes.begin(); it != m_sceneMeshes.end();)
            {
                if (expired(it->second.lastUsedFrame))
                    it = m_sceneMeshes.erase(it);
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
        }

        void OpenGLRenderPipeline::Destroy()
        {
            if (m_context && m_window)
            {
                SDL_Window* sdlWindow = static_cast<SDL_Window*>(m_window->GetBackendHandle());
                SDL_GL_MakeCurrent(sdlWindow, static_cast<SDL_GLContext>(m_context));
            }

            if (m_renderTarget)
                m_renderTarget->Destroy();

            m_uniformBuffer = UniformBuffer();
            m_sceneMeshes.clear();
            m_sceneTextures.clear();
            m_texture = Texture();
            m_sampler = Sampler();
            m_shaders.clear();
            m_shaderPack.reset();

            if (m_context)
            {
                SDL_GL_MakeCurrent(nullptr, nullptr);
                SDL_GL_DestroyContext(static_cast<SDL_GLContext>(m_context));
                m_context = nullptr;
            }
            RenderPipeline::Destroy();
        }
    }
}