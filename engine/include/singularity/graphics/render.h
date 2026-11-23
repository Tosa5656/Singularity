#pragma once

#include <singularitylib_export.h>

namespace Singularity
{
    class Window;

    class SINGULARITY_EXPORT RenderPipeline
    {
    public:
        virtual ~RenderPipeline() = default;

        virtual void Init(Window* window) { m_window = window; m_isInitialized = true; }
        virtual void Draw() {}
        virtual void Destroy() { m_isInitialized = false; m_window = nullptr; }
    protected:
        Window* m_window = nullptr;
        bool m_isInitialized = false;
    };

    class SINGULARITY_EXPORT NoneRenderPipeline : public Singularity::RenderPipeline
    {
    public:
        NoneRenderPipeline() = default;
        ~NoneRenderPipeline() = default;

        void Init(Window* window) override {};
        void Draw() override {};
        void Destroy() override {};
    };
}
