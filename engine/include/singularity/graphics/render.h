#pragma once

#include <singularitylib_export.h>

namespace Singularity
{
    struct ApplicationProperties;
    class Window;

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
        virtual void Destroy() { m_isInitialized = false; m_window = nullptr; }
    protected:
        ApplicationProperties* m_applicationProperties = nullptr;
        Window* m_window = nullptr;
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
