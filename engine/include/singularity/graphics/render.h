#pragma once

#include <chrono>
#include <cstdint>
#include <string>

#include <singularitylib_export.h>

#include "rendertarget.h"

namespace Singularity
{
    struct ApplicationProperties;
    class Window;

    namespace Scene
    {
        class Scene;
        class SceneManager;
    }

    namespace Components
    {
        class Camera;
    }

#ifdef SINGULARITY_ENABLE_DEBUG
    class Debug;
#endif

    struct SINGULARITY_EXPORT RenderStatistics
    {
        float frameTimeMs = 0.0f;
        float renderTimeMs = 0.0f;
        std::uint32_t drawCalls = 0;
        std::uint32_t meshes = 0;
        std::uint32_t textures = 0;
        std::uint32_t shaders = 0;
        std::uint64_t vertices = 0;
        std::uint64_t indices = 0;
        std::uint32_t width = 0;
        std::uint32_t height = 0;
    };

    class SINGULARITY_EXPORT RenderPipeline
    {
    public:
        virtual ~RenderPipeline() = default;

        virtual void Init(ApplicationProperties* application_properties, Window* window)
        {
            m_applicationProperties = application_properties;
            m_window = window;
            m_isInitialized = true;
        }
        virtual void Draw() {}
        virtual void Destroy()
        {
            m_renderTarget = nullptr;
#ifdef SINGULARITY_ENABLE_DEBUG
            m_debug = nullptr;
#endif
            m_isInitialized = false;
            m_window = nullptr;
            m_scene = nullptr;
            m_sceneManager = nullptr;
            m_camera = nullptr;
        }

#ifdef SINGULARITY_ENABLE_DEBUG
        virtual bool InitDebug(Debug& debug)
        {
            (void)debug;
            return false;
        }
        virtual void ShutdownDebug(Debug& debug)
        {
            (void)debug;
        }
        virtual void NewDebugFrame(Debug& debug)
        {
            (void)debug;
        }

        virtual bool ReloadTexture(const std::string& path)
        {
            (void)path;
            return false;
        }

        virtual bool ReloadShaderPack()
        {
            return false;
        }

        virtual void WaitDebugIdle() {}
#endif

        void SetScene(Scene::Scene* scene) { m_scene = scene; }
        Scene::Scene* GetScene() const { return m_scene; }

        void SetSceneManager(Scene::SceneManager* sceneManager) { m_sceneManager = sceneManager; }
        Scene::SceneManager* GetSceneManager() const { return m_sceneManager; }

        void SetCamera(Components::Camera* camera) { m_camera = camera; }
        [[nodiscard]] Components::Camera* GetCamera() const { return m_camera; }

        virtual void SetRenderTarget(RenderTarget* target) { m_renderTarget = target; }
        [[nodiscard]] RenderTarget* GetRenderTarget() const { return m_renderTarget; }

#ifdef SINGULARITY_ENABLE_DEBUG
        [[nodiscard]] Debug* GetDebug() const { return m_debug; }
        virtual void SetWireframe(bool enabled) { m_wireframe = enabled; }
        virtual bool IsWireframe() { return m_wireframe; }
#endif
        [[nodiscard]] const RenderStatistics& GetStatistics() const { return m_statistics; }

        Scene::Scene* GetRenderScene() const;
        [[nodiscard]] Components::Camera* GetRenderCamera() const;
    protected:
        void BeginFrameStatistics();
        void EndFrameStatistics();

        ApplicationProperties* m_applicationProperties = nullptr;
        Window* m_window = nullptr;
        Scene::Scene* m_scene = nullptr;
        Scene::SceneManager* m_sceneManager = nullptr;
        Components::Camera* m_camera = nullptr;
        RenderTarget* m_renderTarget = nullptr;
#ifdef SINGULARITY_ENABLE_DEBUG
        Debug* m_debug = nullptr;
        bool m_wireframe;
#endif
        bool m_isInitialized = false;
        RenderStatistics m_statistics;

    private:
        std::chrono::steady_clock::time_point m_statisticsFrameStart;
        std::chrono::steady_clock::time_point m_statisticsPreviousFrameStart;
        bool m_statisticsHasPreviousFrame = false;
    };

    class SINGULARITY_EXPORT NoneRenderPipeline : public Singularity::RenderPipeline
    {
    public:
        NoneRenderPipeline() = default;
        ~NoneRenderPipeline() = default;

        void Init(ApplicationProperties* application_properties, Window* window) override
        {
            RenderPipeline::Init(application_properties, window);
        }
        void Draw() override {}
        void Destroy() override { RenderPipeline::Destroy(); }
    };
}