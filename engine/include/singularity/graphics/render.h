#pragma once

#include <singularitylib_export.h>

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
            m_isInitialized = false;
            m_window = nullptr;
            m_scene = nullptr;
            m_sceneManager = nullptr;
            m_camera = nullptr;
        }

        void SetScene(Scene::Scene* scene) { m_scene = scene; }
        Scene::Scene* GetScene() const { return m_scene; }

        void SetSceneManager(Scene::SceneManager* sceneManager) { m_sceneManager = sceneManager; }
        Scene::SceneManager* GetSceneManager() const { return m_sceneManager; }

        void SetCamera(Components::Camera* camera) { m_camera = camera; }
        [[nodiscard]] Components::Camera* GetCamera() const { return m_camera; }

        Scene::Scene* GetRenderScene() const;
        [[nodiscard]] Components::Camera* GetRenderCamera() const;
    protected:
        ApplicationProperties* m_applicationProperties = nullptr;
        Window* m_window = nullptr;
        Scene::Scene* m_scene = nullptr;
        Scene::SceneManager* m_sceneManager = nullptr;
        Components::Camera* m_camera = nullptr;
        bool m_isInitialized = false;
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