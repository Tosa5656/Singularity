#pragma once

#include <cstdint>
#include <string>

#include <singularity/components/component.h>
#include <singularity/graphics/rendertarget.h>
#include <singularity/utils/logger.h>

using namespace Singularity;

class TargetResizer final : public Components::Component
{
public:
    TargetResizer(RenderTarget* openGlTarget, RenderTarget* vulkanTarget)
        : m_openGlTarget(openGlTarget)
        , m_vulkanTarget(vulkanTarget)
    {
    }

    void Update(float deltaTime) override
    {
        m_elapsed += deltaTime;

        if (!m_resized && m_elapsed >= 2.0f)
        {
            m_resized = true;
            ResizeTargets(1280, 720, 1280, 720, "original size");
        }
        else if (m_resized && !m_restored && m_elapsed >= 5.0f)
        {
            m_restored = true;
            ResizeTargets(1280, 720, 1280, 720, "original size");
        }
    }

private:
    static void Report(const char* backend, RenderTarget* target, const char* stage)
    {
        if (!target)
            return;

        Utils::Logger::LogInfo(
            "Example",
            std::string(backend) + " render target " + stage + ": " +
                std::to_string(target->GetWidth()) + "x" + std::to_string(target->GetHeight()) +
                ", valid: " + (target->IsValid() ? "yes" : "no") +
                ", texture id: " +
                std::to_string(reinterpret_cast<uintptr_t>(target->GetTextureId())));
    }

    void ResizeTargets(uint32_t openGlWidth,
                       uint32_t openGlHeight,
                       uint32_t vulkanWidth,
                       uint32_t vulkanHeight,
                       const char* stage)
    {
        if (m_openGlTarget)
        {
            m_openGlTarget->Resize(openGlWidth, openGlHeight);
            Report("OpenGL", m_openGlTarget, stage);
        }
        if (m_vulkanTarget)
        {
            m_vulkanTarget->Resize(vulkanWidth, vulkanHeight);
            Report("Vulkan", m_vulkanTarget, stage);
        }
    }

    RenderTarget* m_openGlTarget = nullptr;
    RenderTarget* m_vulkanTarget = nullptr;
    float m_elapsed = 0.0f;
    bool m_resized = false;
    bool m_restored = false;
};