#include "singularity/components/meshrenderer.h"

namespace Singularity
{
    namespace Components
    {
        MeshRenderer::MeshRenderer() = default;

        MeshRenderer::~MeshRenderer() = default;

        void MeshRenderer::SetMesh(Mesh* mesh)
        {
            m_meshAssetId = mesh ? mesh->GetAssetId() : kInvalidAssetId;
        }

        void MeshRenderer::SetMeshAsset(AssetId assetId)
        {
            m_meshAssetId = assetId;
        }

        Mesh* MeshRenderer::GetMesh() const
        {
            return Mesh::FindByAssetId(m_meshAssetId);
        }

        AssetId MeshRenderer::GetMeshAsset() const
        {
            return m_meshAssetId;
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

            SINGULARITY_PROPERTY(MeshRenderer, m_meshAssetId, "mesh", Asset,
                DisplayName("Mesh"), AssetType("Mesh"));
            SINGULARITY_PROPERTY(MeshRenderer, m_isRendering, "rendering", Bool,
                DisplayName("Rendering"));
        }
    }
}