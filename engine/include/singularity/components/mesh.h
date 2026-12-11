#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <singularity/graphics/vertices.h>
#include <singularitylib_export.h>

#include <singularity/core/id.h>
#include <singularity/reflection/registration.h>

#include "component.h"

namespace Singularity
{
    namespace Components
    {
        class SINGULARITY_EXPORT Mesh : public Component
        {
        public:
            Mesh();
            ~Mesh() override;

            Mesh(const Mesh&) = delete;
            Mesh& operator=(const Mesh&) = delete;

            bool LoadModel(const std::string& path);

            const std::vector<Vertex>& GetVertices() const;
            const std::vector<uint32_t>& GetIndices() const;
            uint32_t GetVertexCount() const;
            uint32_t GetIndexCount() const;

            [[nodiscard]] const std::string& GetSourcePath() const;
            [[nodiscard]] AssetId GetAssetId() const;

            uint32_t GetId() const;
            uint64_t GetRevision() const;

            static Mesh* FindById(uint32_t id);
            static Mesh* FindByAssetId(AssetId assetId);
            static std::vector<Mesh*> GetAll();
            static bool IsAlive(uint32_t id);

            void Serialize(Serialization::Json& json) const override;
            void Deserialize(const Serialization::Json& json) override;

            SINGULARITY_DECLARE_COMPONENT(Mesh, "Singularity.Components.Mesh")
        private:
            std::vector<Vertex> m_vertices;
            std::vector<uint32_t> m_indices;
            std::string m_sourcePath;
            uint32_t m_id = 0;
            uint64_t m_revision = 0;
        };
    }
}