#include "singularity/components/meshrenderer.h"

#include <singularity/serialization/value.h>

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

        void MeshRenderer::Serialize(Serialization::Json& json) const
        {
            json["mesh"] = Serialization::EncodeAssetId(m_meshAssetId);
            json["rendering"] = m_isRendering;
        }

        void MeshRenderer::Deserialize(const Serialization::Json& json)
        {
            if (const auto mesh = json.find("mesh"); mesh != json.end())
            {
                if (const auto assetId = Serialization::DecodeAssetId(*mesh))
                    m_meshAssetId = *assetId;
            }

            if (const auto rendering = json.find("rendering"); rendering != json.end() && rendering->is_boolean())
                m_isRendering = rendering->get<bool>();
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