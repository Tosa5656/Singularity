#include "singularity/core/application.h"
#include "singularity/audio/audio.h"
#include "singularity/scene/scene.h"
#include "singularity/core/sdl_video_lifetime.h"
#include "singularity/core/window_event_utils.h"

#include <chrono>
#include <algorithm>

namespace Singularity
{
    std::unordered_map<SDL_WindowID, Window*> Application::s_windows;

    Window* Application::GetWindowByBackendHandle(void* backendWindow) const
    {
        for (auto& [id, window] : s_windows)
        {
            if (window && window->GetBackendHandle() == backendWindow)
                return window;
        }

        return nullptr;
    }

    Application::Application(const ApplicationProperties& properties, const Utils::LoggerSetupInfo& loggerSetupInfo)
        : m_appProperties(properties),
          m_sdlLifetime(std::make_unique<SdlVideoLifetime>())
    {
        m_isRunning = true;
        Utils::Logger::Setup(loggerSetupInfo);

        m_audioDevice = std::make_unique<Audio::AudioDevice>();
        (void)m_audioDevice->Init();
    }

    Application::~Application()
    {
        Destroy();
    }

    Application::Application(Application&&) noexcept = default;
    Application& Application::operator=(Application&&) noexcept = default;

    void Application::EnsureVulkanInstance(const WindowProperties& properties)
    {
#ifdef SINGULARITY_ENABLE_VULKAN
        if (properties.api != GraphicsAPI::Vulkan || m_vulkanInstance)
            return;

        Vulkan::VulkanRenderPipeline::LoadLibrary();
        m_vulkanInstance = Vulkan::VulkanRenderPipeline::CreateInstance(m_appProperties);
#else
        if (properties.api == GraphicsAPI::Vulkan)
            throw std::runtime_error("Vulkan backend is disabled in this build");
#endif
    }

    Window* Application::CreateWindow(const WindowProperties& properties)
    {
        EnsureVulkanInstance(properties);

#ifdef SINGULARITY_ENABLE_VULKAN
        void* backendContext = m_vulkanInstance.get();
#else
        void* backendContext = nullptr;
#endif
        Window* window = new Window(properties, &m_appProperties, backendContext);

        if (m_audioDevice && m_audioDevice->IsValid())
            (void)window->InitAudio(*m_audioDevice);

        SDL_WindowID id = SDL_GetWindowID(static_cast<SDL_Window*>(window->GetBackendHandle()));
        s_windows[id] = window;
        m_isRunning = true;
        return window;
    }

    void Application::DestroyWindow(Window* window)
    {
        if (!window)
            return;

        auto id = SDL_GetWindowID(static_cast<SDL_Window*>(window->GetBackendHandle()));
        s_windows.erase(id);
        delete window;

        if (s_windows.empty())
            m_isRunning = false;
    }

    void Application::AddScene(Scene::Scene &scene)
    {
        if (std::find(m_scenes.begin(), m_scenes.end(), &scene) == m_scenes.end())
            m_scenes.push_back(&scene);
    }

    void Application::RemoveScene(Scene::Scene &scene)
    {
        std::erase(m_scenes, &scene);
    }

    void Application::RefreshScenes()
    {
        std::erase_if(m_scenes, [](Scene::Scene* scene)
    {
        return !Scene::Scene::IsAlive(scene);
    });

        for (auto& [id, window] : s_windows)
        {
            if (!window->GetPipeline())
                continue;

            if (Scene::Scene* scene = window->GetPipeline()->GetRenderScene())
                AddScene(*scene);
        }
    }

    void Application::Run()
    {
        RefreshScenes();

        for (Scene::Scene* scene : m_scenes)
        {
            if (Scene::Scene::IsAlive(scene))
            {
                scene->Awake();
                scene->Start();
            }
        }

        m_loop.Reset();

        m_loop.SetFixedUpdateCallback([this](float fixedDelta)
        {
            for (size_t i = 0; i < m_scenes.size(); ++i)
            {
                Scene::Scene* scene = m_scenes[i];
                if (Scene::Scene::IsAlive(scene))
                    scene->FixedUpdate(fixedDelta);
            }
        });

        m_loop.SetUpdateCallback([this](float deltaTime)
        {
            const float alpha = m_loop.GetTime().GetAlpha();

            for (size_t i = 0; i < m_scenes.size(); ++i)
            {
                Scene::Scene* scene = m_scenes[i];
                if (!Scene::Scene::IsAlive(scene))
                    continue;

                scene->SetInterpolationAlpha(alpha);
                scene->Update(deltaTime);
            }
        });

        auto previousTime = std::chrono::steady_clock::now();

        while (m_isRunning)
        {
            PollEvents();
            if (!m_isRunning)
                break;

            RefreshScenes();

            const auto currentTime = std::chrono::steady_clock::now();
            const double rawDelta =
                std::chrono::duration<double>(currentTime - previousTime).count();
            previousTime = currentTime;

            m_loop.Tick(rawDelta);

            for (auto& [id, window] : s_windows)
                if (!window->IsMinimized())
                    window->Render();
        }
    }

    void Application::Run(Scene::Scene &scene)
    {
        for (auto& [id, window] : s_windows)
            window->SetScene(&scene);

        AddScene(scene);
        Run();
    }

    void Application::PollEvents()
    {
        std::vector<Window*> windowsToClose;
        SDL_Event event;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT)
            {
                for (auto& [id, window] : s_windows)
                    window->HandleEvent(&event);

                Destroy();
                return;
            }

            SDL_WindowID windowID{};
            if (!TryGetEventWindowID(event, windowID))
                continue;

            auto it = s_windows.find(windowID);
            if (it == s_windows.end())
                continue;

            auto* window = it->second;
            window->HandleEvent(&event);

            if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED || event.type == SDL_EVENT_WINDOW_FOCUS_LOST)
            {
                auto focusIt = s_windows.find(windowID);
                if (focusIt == s_windows.end())
                    continue;

                auto* focusedWindow = focusIt->second;
                SDL_Window* backendWindow =
                    static_cast<SDL_Window*>(focusedWindow->GetBackendHandle());
                if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED)
                    focusedWindow->GetInputManager()->PushFocus(backendWindow);
                else
                    focusedWindow->GetInputManager()->PopFocus(backendWindow);
            }

            if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                std::find(windowsToClose.begin(), windowsToClose.end(), window) == windowsToClose.end())
                    windowsToClose.push_back(window);
        }

        for (auto* window : windowsToClose)
            DestroyWindow(window);

        for (auto& entry : s_windows)
            entry.second->UpdateInput();
    }

    void Application::Destroy()
    {
        while (!s_windows.empty())
            DestroyWindow(s_windows.begin()->second);

        m_audioDevice.reset();

#ifdef SINGULARITY_ENABLE_VULKAN
        m_vulkanInstance.reset();
#endif
        m_isRunning = false;
    }
}