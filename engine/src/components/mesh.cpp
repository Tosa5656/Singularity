#include "singularity/components/mesh.h"
#include "singularity/utils/logger.h"

#include <algorithm>
#include <atomic>
#include <exception>
#include <unordered_map>
#include <utility>

#include <singularity/utils/resources.h>

namespace Singularity
{
    namespace Components
    {
        namespace
        {
            std::atomic<uint32_t> s_nextMeshId{1};

            std::unordered_map<uint32_t, Mesh*>& MeshRegistry()
            {
                static std::unordered_map<uint32_t, Mesh*> meshes;
                return meshes;
            }
        }

        Mesh::Mesh()
        {
            m_id = s_nextMeshId.fetch_add(1, std::memory_order_relaxed);
            MeshRegistry().emplace(m_id, this);
        }

        Mesh::~Mesh()
        {
            MeshRegistry().erase(m_id);
        }

        bool Mesh::LoadModel(const std::string& path)
        {
            try
            {
                Utils::ModelData model = Utils::ResourceManager::LoadModel(path);
                m_vertices = std::move(model.vertices);
                m_indices = std::move(model.indices);
                m_sourcePath = path;
                ++m_revision;
                return true;
            }
            catch (const std::exception& exception)
            {
                Utils::Logger::LogError("Mesh", "Failed to load model '" + path + "': " + exception.what(),
                    Utils::LoggerErrorType::NonCritical);
                return false;
            }
        }

        const std::vector<Vertex>& Mesh::GetVertices() const
        {
            return m_vertices;
        }

        const std::vector<uint32_t>& Mesh::GetIndices() const
        {
            return m_indices;
        }

        uint32_t Mesh::GetVertexCount() const
        {
            return static_cast<uint32_t>(m_vertices.size());
        }

        uint32_t Mesh::GetIndexCount() const
        {
            return static_cast<uint32_t>(m_indices.size());
        }

        uint32_t Mesh::GetId() const
        {
            return m_id;
        }

        uint64_t Mesh::GetRevision() const
        {
            return m_revision;
        }

        const std::string& Mesh::GetSourcePath() const
        {
            return m_sourcePath;
        }

        AssetId Mesh::GetAssetId() const
        {
            return HashAssetPath(m_sourcePath);
        }

        Mesh* Mesh::FindById(uint32_t id)
        {
            auto it = MeshRegistry().find(id);
            return it == MeshRegistry().end() ? nullptr : it->second;
        }

        Mesh* Mesh::FindByAssetId(AssetId assetId)
        {
            if (assetId == kInvalidAssetId)
                return nullptr;

            for (const auto& entry : MeshRegistry())
            {
                if (entry.second && entry.second->GetAssetId() == assetId)
                    return entry.second;
            }

            return nullptr;
        }

        std::vector<Mesh*> Mesh::GetAll()
        {
            std::vector<Mesh*> meshes;
            meshes.reserve(MeshRegistry().size());
            for (const auto& entry : MeshRegistry())
            {
                if (entry.second)
                    meshes.push_back(entry.second);
            }

            std::sort(meshes.begin(), meshes.end(),
                [](const Mesh* left, const Mesh* right)
                {
                    return left->GetId() < right->GetId();
                });
            return meshes;
        }

        bool Mesh::IsAlive(uint32_t id)
        {
            return MeshRegistry().find(id) != MeshRegistry().end();
        }

        void Mesh::Serialize(Serialization::Json& json) const
        {
            json["sourcePath"] = m_sourcePath;
        }

        void Mesh::Deserialize(const Serialization::Json& json)
        {
            const auto sourcePath = json.find("sourcePath");
            if (sourcePath == json.end() || !sourcePath->is_string())
                return;

            const std::string& path = sourcePath->get_ref<const std::string&>();
            if (!path.empty())
                LoadModel(path);
        }

        SINGULARITY_REGISTER_COMPONENT(Mesh, Component, Reflection::TypeFlags::Hidden)
        {
            using namespace Reflection;

            SINGULARITY_PROPERTY(Mesh, m_sourcePath, "sourcePath", String,
                DisplayName("Source Path"),
                AssetPathFlag(),
                AssetType("Mesh"));
        }
    }
}