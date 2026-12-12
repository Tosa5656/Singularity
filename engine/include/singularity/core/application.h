#pragma once

#include <singularitylib_export.h>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <singularity/graphics/window.h>
#include <singularity/utils/logger.h>
#include "engine_loop.h"

namespace Singularity
{
    class SdlVideoLifetime;

    namespace Audio
    {
        class AudioDevice;
    }

    struct SINGULARITY_EXPORT Version
    {
        uint32_t major = SINGULARITY_VERSION_MAJOR;
        uint32_t minor = SINGULARITY_VERSION_MINOR;
        uint32_t patch = SINGULARITY_VERSION_PATCH;
    };

    struct SINGULARITY_EXPORT ApplicationProperties
    {
        std::string title = "Singularity Engine";
        Version version = Version(SINGULARITY_VERSION_MAJOR, SINGULARITY_VERSION_MINOR, SINGULARITY_VERSION_PATCH);
    };

    class SINGULARITY_EXPORT Application
    {
    public:
        explicit Application(const ApplicationProperties& properties = ApplicationProperties(), const Utils::LoggerSetupInfo& loggerSetupInfo = Utils::LoggerSetupInfo());
        ~Application();

        Application(const Application&) = delete;
        Application& operator=(const Application&) = delete;
        Application(Application&&) noexcept;
        Application& operator=(Application&&) noexcept;

        Window* CreateWindow(const WindowProperties& properties = WindowProperties());
        void DestroyWindow(Window* window);

        void AddScene(Scene::Scene& scene);
        void RemoveScene(Scene::Scene& scene);

        void Run();
        void Run(Scene::Scene& scene);

        bool IsRunning() const { return m_isRunning; }

        EngineLoop& GetLoop() { return m_loop; }
        const EngineLoop& GetLoop() const { return m_loop; }
        const Time& GetTime() const { return m_loop.GetTime(); }

        void PollEvents();
        void Destroy();

        [[nodiscard]] Window* GetWindowByBackendHandle(void* backendWindow) const;
        [[nodiscard]] Audio::AudioDevice* GetAudioDevice() const { return m_audioDevice.get(); }
    private:
        void EnsureVulkanInstance(const WindowProperties& properties);
        void RefreshScenes();

        static std::unordered_map<SDL_WindowID, Window*> s_windows;

        ApplicationProperties m_appProperties;
        std::unique_ptr<SdlVideoLifetime> m_sdlLifetime;
        std::unique_ptr<Audio::AudioDevice> m_audioDevice;
#ifdef SINGULARITY_ENABLE_VULKAN
        std::unique_ptr<Vulkan::Instance> m_vulkanInstance;
#endif
        bool m_isRunning = false;
        std::vector<Scene::Scene*> m_scenes;
        EngineLoop m_loop;
    };
}