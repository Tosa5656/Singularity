#include "singularity/serialization/scene_serializer.h"

#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <unordered_map>
#include <utility>

#include "singularity/components/component.h"
#include "singularity/components/transform.h"
#include "singularity/reflection/type_info.h"
#include "singularity/scene/gameobject.h"
#include "singularity/scene/scene.h"
#include "singularity/serialization/value.h"

namespace Singularity
{
    namespace Serialization
    {
        namespace
        {
            std::optional<ObjectId> DecodeObjectId(const Json& value)
            {
                const std::optional<std::uint64_t> id = DecodeUInt64(value);
                if (!id || *id == kInvalidObjectId)
                    return std::nullopt;

                return static_cast<ObjectId>(*id);
            }

            Json EncodeComponent(const Components::Component& component)
            {
                Json entry = Json::object();
                entry["type"] = component.GetTypeName();
                entry["enabled"] = component.IsEnabled();

                Json data = Json::object();
                component.Serialize(data);
                if (!data.empty())
                    entry["data"] = std::move(data);

                return entry;
            }

            Json EncodeGameObject(const Scene::GameObject& object)
            {
                Json entry = Json::object();
                entry["id"] = EncodeUInt64(object.GetId());
                entry["name"] = object.GetName();
                entry["active"] = object.IsActiveSelf();
                entry["parentId"] = object.GetParent() ? EncodeUInt64(object.GetParent()->GetId()) : Json(nullptr);

                if (const Components::Transform* transform = object.GetTransform())
                {
                    Json transformData = Json::object();
                    transform->Serialize(transformData);
                    entry["transform"] = std::move(transformData);
                }

                Json components = Json::array();
                for (const std::unique_ptr<Components::Component>& component : object.GetComponents())
                {
                    if (!component || component->IsDestroyed())
                        continue;

                    if (dynamic_cast<const Components::Transform*>(component.get()))
                        continue;

                    components.push_back(EncodeComponent(*component));
                }
                entry["components"] = std::move(components);

                return entry;
            }

            Error ValidateDocument(const Json& root)
            {
                if (!root.is_object())
                    return Error(ErrorCode::InvalidDocument, "Root value must be an object");

                const auto version = root.find("formatVersion");
                if (version == root.end() || !version->is_number_unsigned())
                    return Error(ErrorCode::InvalidDocument, "formatVersion must be an unsigned integer");

                const auto formatVersion = version->get<std::uint64_t>();
                if (formatVersion != 1 && formatVersion != SceneSerializer::kFormatVersion)
                    return Error(ErrorCode::UnsupportedVersion, "Unsupported format version " + version->dump());

                const auto sceneName = root.find("name");
                if (sceneName != root.end() && !sceneName->is_string())
                    return Error(ErrorCode::InvalidDocument, "Scene name must be a string");

                const auto objects = root.find("objects");
                if (objects == root.end() || !objects->is_array())
                    return Error(ErrorCode::InvalidDocument, "objects must be an array");

                std::unordered_set<ObjectId> objectIds;
                std::unordered_map<ObjectId, ObjectId> parents;

                for (const Json& entry : *objects)
                {
                    if (!entry.is_object())
                        return Error(ErrorCode::InvalidDocument, "Object entry must be an object");

                    const auto name = entry.find("name");
                    if (name != entry.end() && !name->is_string())
                        return Error(ErrorCode::InvalidDocument, "Object name must be a string");

                    const auto active = entry.find("active");
                    if (active != entry.end() && !active->is_boolean())
                        return Error(ErrorCode::InvalidDocument, "Object active flag must be a boolean");

                    const auto id = entry.find("id");
                    if (formatVersion >= 2 && id == entry.end())
                        return Error(ErrorCode::InvalidDocument, "Object id is required");
                    if (id != entry.end())
                    {
                        const std::optional<ObjectId> objectId = DecodeObjectId(*id);
                        if (!objectId)
                            return Error(ErrorCode::InvalidDocument, "Object id must be a positive decimal string");

                        if (!objectIds.insert(*objectId).second)
                            return Error(ErrorCode::Duplicate, "Duplicate object id " + std::to_string(*objectId));
                    }

                    const auto parent = entry.find("parentId");
                    if (formatVersion >= 2 && parent == entry.end())
                        return Error(ErrorCode::InvalidDocument, "Object parentId is required");
                    if (parent != entry.end() && !parent->is_null())
                    {
                        const auto parentId = DecodeObjectId(*parent);
                        if (!parentId || id == entry.end())
                            return Error(ErrorCode::InvalidDocument, "parentId must reference an object id or be null");
                        parents.emplace(*DecodeObjectId(*id), *parentId);
                    }

                    const auto transform = entry.find("transform");
                    if (transform != entry.end() && !transform->is_object())
                        return Error(ErrorCode::InvalidDocument, "Object transform must be an object");

                    const auto components = entry.find("components");
                    if (components == entry.end())
                        continue;

                    if (!components->is_array())
                        return Error(ErrorCode::InvalidDocument, "Object components must be an array");

                    for (const Json& component : *components)
                    {
                        if (!component.is_object())
                            return Error(ErrorCode::InvalidDocument, "Component entry must be an object");

                        const auto type = component.find("type");
                        if (type == component.end() || !type->is_string())
                            return Error(ErrorCode::InvalidDocument, "Component type must be a string");

                        const std::string typeName = type->get<std::string>();
                        if (typeName == Components::Transform::kTypeName)
                            continue;

                        const Reflection::TypeInfo* typeInfo = Reflection::TypeRegistry::Get().Find(typeName);
                        if (!typeInfo || !typeInfo->create)
                            return Error(ErrorCode::UnknownType, "Unknown component type '" + typeName + "'");

                        const auto enabled = component.find("enabled");
                        if (enabled != component.end() && !enabled->is_boolean())
                            return Error(ErrorCode::InvalidDocument, "Component enabled flag must be a boolean");

                        const auto data = component.find("data");
                        if (data != component.end() && !data->is_object())
                            return Error(ErrorCode::InvalidDocument, "Component data must be an object");
                    }
                }

                for (const auto& [objectId, parentId] : parents)
                {
                    if (objectId == parentId)
                        return Error(ErrorCode::InvalidDocument, "An object cannot be its own parent");
                    if (!objectIds.contains(parentId))
                        return Error(ErrorCode::InvalidDocument, "Unknown parent id " + std::to_string(parentId));
                }
                std::unordered_map<ObjectId, uint8_t> states;
                for (ObjectId id : objectIds)
                {
                    std::vector<ObjectId> path;
                    ObjectId current = id;
                    while (current != kInvalidObjectId && states[current] != 2)
                    {
                        if (states[current] == 1)
                            return Error(ErrorCode::InvalidDocument, "Object hierarchy contains a cycle");
                        states[current] = 1;
                        path.push_back(current);
                        const auto parent = parents.find(current);
                        current = parent != parents.end() ? parent->second : kInvalidObjectId;
                    }
                    for (ObjectId visited : path)
                        states[visited] = 2;
                }
                return {};
            }

            Error ValidateScene(const Scene::Scene& scene)
            {
                for (const std::unique_ptr<Scene::GameObject>& object : scene.GetGameObjects())
                {
                    if (!object || object->IsDestroyed())
                        continue;

                    if (const Scene::GameObject* parent = object->GetParent())
                    {
                        if (parent->IsDestroyed() || parent->GetScene() != &scene ||
                            scene.GetGameObjectById(parent->GetId()) != parent)
                            return Error(ErrorCode::InvalidDocument, "Object parent does not belong to the scene");
                    }

                    for (const std::unique_ptr<Components::Component>& component : object->GetComponents())
                    {
                        if (!component || component->IsDestroyed())
                            continue;

                        if (dynamic_cast<const Components::Transform*>(component.get()))
                            continue;

                        const Reflection::TypeInfo* typeInfo =
                            Reflection::TypeRegistry::Get().Find(component->GetTypeId());
                        if (!typeInfo || !typeInfo->create)
                            return Error(ErrorCode::UnknownType,
                                "Component '" + std::string(component->GetTypeName()) +
                                    "' is not registered for serialization");
                    }
                }

                return {};
            }
        }

        Result<std::string> SceneSerializer::Serialize(const Scene::Scene& scene)
        {
            const Error validation = ValidateScene(scene);
            if (validation)
                return validation;

            Json root = Json::object();
            root["formatVersion"] = kFormatVersion;
            root["name"] = scene.GetName();

            Json objects = Json::array();
            for (const Scene::GameObject* object : scene.GetHierarchyGameObjects())
            {
                if (!object || object->IsDestroyed())
                    continue;

                objects.push_back(EncodeGameObject(*object));
            }
            root["objects"] = std::move(objects);

            return root.dump(4, ' ', false, Json::error_handler_t::replace);
        }

        Result<void> SceneSerializer::Deserialize(std::string_view document, Scene::Scene& target)
        {
            if (document.empty())
                return Error(ErrorCode::ParseFailed, "Document is empty");

            const Json root = Json::parse(document.data(), document.data() + document.size(), nullptr, false);
            if (root.is_discarded())
                return Error(ErrorCode::ParseFailed, "Document is not valid JSON");

            const Error validation = ValidateDocument(root);
            if (validation)
                return validation;

            for (const std::unique_ptr<Scene::GameObject>& object : target.GetGameObjects())
            {
                if (object && !object->IsDestroyed())
                    return Error(ErrorCode::InvalidArgument, "Target scene must be empty");
            }

            Scene::Scene scene(root.value("name", target.GetName()));

            std::vector<Scene::GameObject*> objects;
            objects.reserve(root.at("objects").size());
            for (const Json& entry : root.at("objects"))
            {
                const auto id = entry.find("id");
                const std::optional<ObjectId> objectId =
                    id != entry.end() ? DecodeObjectId(*id) : std::nullopt;
                const std::string name = entry.value("name", std::string("GameObject"));

                Scene::GameObject* object = objectId
                    ? scene.CreateGameObject(*objectId, name)
                    : scene.CreateGameObject(name);
                if (!object)
                    return Error(ErrorCode::Failed, "Failed to create game object '" + name + "'");
                objects.push_back(object);

                const auto active = entry.find("active");
                if (active != entry.end())
                    object->SetActive(active->get<bool>());

                const auto transform = entry.find("transform");
                if (transform != entry.end())
                {
                    if (Components::Transform* objectTransform = object->GetTransform())
                        objectTransform->Deserialize(*transform);
                }
            }

            size_t index = 0;
            for (const Json& entry : root.at("objects"))
            {
                Scene::GameObject* object = objects[index++];
                const auto parent = entry.find("parentId");
                if (parent != entry.end() && !parent->is_null())
                {
                    const auto result = object->SetParent(scene.GetGameObjectById(*DecodeObjectId(*parent)));
                    if (!result)
                        return result.GetError();
                }
            }

            index = 0;
            for (const Json& entry : root.at("objects"))
            {
                Scene::GameObject* object = objects[index++];
                const auto components = entry.find("components");
                if (components != entry.end())
                {
                    for (const Json& componentEntry : *components)
                    {
                        const std::string typeName = componentEntry.at("type").get<std::string>();
                        if (typeName == Components::Transform::kTypeName)
                            continue;

                        const Reflection::TypeInfo* typeInfo =
                            Reflection::TypeRegistry::Get().Find(typeName);
                        if (!typeInfo || !typeInfo->create)
                            return Error(ErrorCode::UnknownType, "Unknown component type '" + typeName + "'");

                        std::unique_ptr<Components::Component> component = typeInfo->create();
                        if (!component)
                            return Error(ErrorCode::Failed, "Failed to instantiate component '" + typeName + "'");

                        Components::Component* added = object->AddComponent(std::move(component));
                        if (!added)
                            return Error(ErrorCode::Failed, "Failed to attach component '" + typeName + "'");

                        const auto data = componentEntry.find("data");
                        if (data != componentEntry.end())
                            added->Deserialize(*data);

                        const auto enabled = componentEntry.find("enabled");
                        if (enabled != componentEntry.end())
                            added->SetEnabled(enabled->get<bool>());
                    }
                }

            }

            target.AdoptObjects(scene);
            return {};
        }

        Result<void> SceneSerializer::SaveToFile(const Scene::Scene& scene, const std::string& filePath)
        {
            const Result<std::string> document = Serialize(scene);
            if (!document)
                return document.GetError();

            std::ofstream stream(filePath, std::ios::binary | std::ios::trunc);
            if (!stream.is_open())
                return Error(ErrorCode::Failed, "Cannot open '" + filePath + "' for writing");

            stream.write(document.Value().data(), static_cast<std::streamsize>(document.Value().size()));
            if (!stream)
                return Error(ErrorCode::Failed, "Failed to write scene to '" + filePath + "'");

            return {};
        }

        Result<void> SceneSerializer::LoadFromFile(const std::string& filePath, Scene::Scene& scene)
        {
            std::ifstream stream(filePath, std::ios::binary);
            if (!stream.is_open())
                return Error(ErrorCode::Failed, "Cannot open '" + filePath + "' for reading");

            const std::string document(
                (std::istreambuf_iterator<char>(stream)),
                std::istreambuf_iterator<char>());

            if (stream.bad())
                return Error(ErrorCode::Failed, "Failed to read scene from '" + filePath + "'");

            return Deserialize(document, scene);
        }
    }
}