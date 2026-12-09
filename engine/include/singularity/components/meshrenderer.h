#pragma once

#include <cstdint>

#include <singularitylib_export.h>

#include <singularity/core/id.h>
#include <singularity/reflection/registration.h>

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
            void SetMeshAsset(AssetId assetId);
            Mesh* GetMesh() const;
            [[nodiscard]] AssetId GetMeshAsset() const;
            bool HasMesh() const;

            void SetRendering(bool rendering);
            bool IsRendering() const;

            void Serialize(Serialization::Json& json) const override;
            void Deserialize(const Serialization::Json& json) override;

            SINGULARITY_DECLARE_COMPONENT(MeshRenderer, "Singularity.Components.MeshRenderer")
        private:
            AssetId m_meshAssetId = kInvalidAssetId;
            bool m_isRendering = true;
        };
    }
}