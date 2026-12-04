#pragma once

#include <cstdint>

#include <singularitylib_export.h>

#include "component.h"
#include "mesh.h"

namespace Singularity
{
    namespace Components
    {
        class SINGULARITY_EXPORT MeshRenderer : public Component
        {
        public:
            MeshRenderer();
            ~MeshRenderer() override;

            void SetMesh(Mesh* mesh);
            Mesh* GetMesh() const;
            bool HasMesh() const;

            void SetRendering(bool rendering);
            bool IsRendering() const;
        private:
            uint32_t m_meshId = 0;
            bool m_isRendering = true;
        };
    }
}