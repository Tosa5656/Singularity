#pragma once

#ifndef SINGULARITY_ENABLE_OPENGL
#error "OpenGL not enabled in CMake!"
#endif

#include "../render.h"
#include <singularitylib_export.h>
#include <glad/gl.h>
#include <iostream>

namespace Singularity
{
    struct ApplicationProperties;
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
        private:
            void* m_context = nullptr;
        };
    }
}