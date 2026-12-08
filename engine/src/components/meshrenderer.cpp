#include "singularity/components/meshrenderer.h"

namespace Singularity
{
    namespace Components
    {
        MeshRenderer::MeshRenderer() = default;

        MeshRenderer::~MeshRenderer() = default;

        void MeshRenderer::SetMesh(Mesh* mesh)
        {
            m_meshId = mesh ? mesh->GetId() : 0;
        }

        Mesh* MeshRenderer::GetMesh() const
        {
            return m_meshId != 0 ? Mesh::FindById(m_meshId) : nullptr;
        }

        bool MeshRenderer::HasMesh() const
        {
            return GetMesh() != nullptr;
        }

        void MeshRenderer::SetRendering(bool rendering)
        {
            m_isRendering = rendering;
        }

        bool MeshRenderer::IsRendering() const
        {
            return m_isRendering;
        }

        SINGULARITY_REGISTER_COMPONENT(MeshRenderer, Component, Reflection::TypeFlags::None)
        {
            using namespace Reflection;

            SINGULARITY_PROPERTY(MeshRenderer, m_meshId, "mesh", Asset,
                DisplayName("Mesh"), AssetType("Mesh"));
            SINGULARITY_PROPERTY(MeshRenderer, m_isRendering, "rendering", Bool,
                DisplayName("Rendering"));
        }
    }
}