#include "singularity/debug/debug.h"

#include <string>
#include <unordered_map>
#include <utility>

#include <imgui.h>
#include <imgui_impl_sdl3.h>

#ifdef SINGULARITY_ENABLE_OPENGL
#include <imgui_impl_opengl3.h>
#endif

#ifdef SINGULARITY_ENABLE_VULKAN
#include <imgui_impl_vulkan.h>
#endif

#include "singularity/graphics/render.h"
#include "singularity/graphics/rendertarget.h"
#include "singularity/graphics/window.h"
#include "singularity/utils/logger.h"

namespace Singularity
{
    struct Debug::Impl
    {
        struct TargetTexture
        {
            void* imageView = nullptr;
            std::uint64_t descriptorSet = 0;
        };

        ImGuiContext* context = nullptr;
        Window* window = nullptr;
        RenderPipeline* pipeline = nullptr;
        RenderTarget* renderTarget = nullptr;
        UiCallback uiCallback;
        GraphicsAPI api = GraphicsAPI::None;
        bool initialized = false;
        std::unordered_map<const RenderTarget*, TargetTexture> targetTextures;
    };

    Debug::Debug()
        : m_impl(std::make_unique<Impl>())
    {
    }

    Debug::~Debug()
    {
        Shutdown();
    }

    Result<void> Debug::Init(Window& window)
    {
        if (m_impl->initialized)
            return Error(ErrorCode::InvalidArgument, "Debug UI is already initialized");

        RenderPipeline* pipeline = window.GetPipeline();
        if (!pipeline)
            return Error(ErrorCode::Failed, "Window has no render pipeline");

        ImGuiContext* context = ImGui::CreateContext();
        if (!context)
            return Error(ErrorCode::Failed, "Failed to create an ImGui context");

        ImGui::SetCurrentContext(context);

        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.IniFilename = nullptr;

        ImGui::StyleColorsDark();

        m_impl->context = context;
        m_impl->window = &window;
        m_impl->pipeline = pipeline;
        m_impl->api = window.GetGraphicsAPI();
        m_impl->renderTarget = window.GetRenderTarget();

        if (!pipeline->InitDebug(*this))
        {
            ImGui::DestroyContext(context);
            m_impl->context = nullptr;
            m_impl->window = nullptr;
            m_impl->pipeline = nullptr;
            m_impl->renderTarget = nullptr;
            m_impl->api = GraphicsAPI::None;
            return Error(ErrorCode::Failed, "Failed to initialize the ImGui renderer backend");
        }

        window.SetDebug(this);
        m_impl->initialized = true;

        Utils::Logger::LogInfo("ImGui",
            "Debug UI initialized for '" + window.GetTitle() + "'");

        return Result<void>();
    }

    void Debug::Shutdown()
    {
        if (!m_impl->context)
            return;

        ImGui::SetCurrentContext(m_impl->context);

        for (auto& [target, texture] : m_impl->targetTextures)
        {
            (void)target;
#ifdef SINGULARITY_ENABLE_VULKAN
            if (texture.descriptorSet != 0)
                ImGui_ImplVulkan_RemoveTexture(
                    reinterpret_cast<VkDescriptorSet>(texture.descriptorSet));
#endif
        }
        m_impl->targetTextures.clear();

        if (m_impl->pipeline)
            m_impl->pipeline->ShutdownDebug(*this);

        if (m_impl->window)
            m_impl->window->SetDebug(nullptr);

        ImGui::DestroyContext(m_impl->context);
        m_impl->context = nullptr;
        m_impl->window = nullptr;
        m_impl->pipeline = nullptr;
        m_impl->renderTarget = nullptr;
        m_impl->uiCallback = nullptr;
        m_impl->api = GraphicsAPI::None;
        m_impl->initialized = false;
    }

    void Debug::SetUiCallback(UiCallback callback)
    {
        m_impl->uiCallback = std::move(callback);
    }

    void Debug::SetRenderTarget(RenderTarget* renderTarget)
    {
        m_impl->renderTarget = renderTarget;
    }

    RenderTarget* Debug::GetRenderTarget() const
    {
        return m_impl->renderTarget;
    }

    Window* Debug::GetWindow() const
    {
        return m_impl->window;
    }

    bool Debug::IsInitialized() const
    {
        return m_impl->initialized;
    }

    void Debug::ProcessEvent(const SDL_Event& event)
    {
        if (!m_impl->initialized || !m_impl->context)
            return;

        ImGui::SetCurrentContext(m_impl->context);
        ImGui_ImplSDL3_ProcessEvent(&event);
    }

    void Debug::Frame()
    {
        if (!m_impl->initialized || !m_impl->context || !m_impl->pipeline)
            return;

        ImGui::SetCurrentContext(m_impl->context);

        ImGui_ImplSDL3_NewFrame();
        m_impl->pipeline->NewDebugFrame(*this);
        ImGui::NewFrame();

        if (m_impl->uiCallback)
            m_impl->uiCallback(*this);

        ImGui::Render();
    }

    void Debug::ShowDemoWindow()
    {
        if (!m_impl->initialized || !m_impl->context)
            return;

        ImGui::SetCurrentContext(m_impl->context);
        ImGui::ShowDemoWindow();
    }

    std::optional<Debug::TextureView> Debug::GetTexture(RenderTarget& target)
    {
        if (!m_impl->initialized || !m_impl->context)
            return std::nullopt;

        ImGui::SetCurrentContext(m_impl->context);

        if (m_impl->api == GraphicsAPI::OpenGL)
        {
            const std::uint64_t texture = target.GetTextureHandle();
            if (texture == 0)
                return std::nullopt;

            return TextureView{ texture, true };
        }

#ifdef SINGULARITY_ENABLE_VULKAN
        if (m_impl->api == GraphicsAPI::Vulkan)
        {
            if (target.GetVulkanColorLayout() !=
                static_cast<std::uint64_t>(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL))
            {
                return std::nullopt;
            }

            const RenderTargetVulkanHandles handles = target.GetVulkanHandles();
            if (!handles.colorImageView)
                return std::nullopt;

            Impl::TargetTexture& texture = m_impl->targetTextures[&target];
            if (texture.imageView != handles.colorImageView)
            {
                if (texture.descriptorSet != 0)
                {
                    ImGui_ImplVulkan_RemoveTexture(
                        reinterpret_cast<VkDescriptorSet>(texture.descriptorSet));
                }

                texture.imageView = handles.colorImageView;
                texture.descriptorSet = reinterpret_cast<std::uint64_t>(
                    ImGui_ImplVulkan_AddTexture(
                        reinterpret_cast<VkImageView>(handles.colorImageView),
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
            }

            if (texture.descriptorSet == 0)
                return std::nullopt;

            return TextureView{ texture.descriptorSet, false };
        }
#endif

        return std::nullopt;
    }

#ifdef SINGULARITY_ENABLE_OPENGL
    void Debug::RenderOpenGL()
    {
        if (!m_impl->initialized || !m_impl->context || m_impl->api != GraphicsAPI::OpenGL)
            return;

        ImGui::SetCurrentContext(m_impl->context);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }
#endif

#ifdef SINGULARITY_ENABLE_VULKAN
    void Debug::RenderVulkan(VkCommandBuffer commandBuffer)
    {
        if (!m_impl->initialized || !m_impl->context || m_impl->api != GraphicsAPI::Vulkan)
            return;

        ImGui::SetCurrentContext(m_impl->context);
        ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), commandBuffer);
    }
#endif
}