#include "singularity/utils/resources.h"

#include <charconv>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

#include <stb_image.h>

namespace Singularity
{
    namespace Utils
    {
        namespace
        {
            struct FaceVertex
            {
                int position = 0;
                int texCoord = 0;
                int normal = 0;

                bool operator==(const FaceVertex& other) const
                {
                    return position == other.position
                        && texCoord == other.texCoord
                        && normal == other.normal;
                }
            };

            struct FaceVertexHash
            {
                size_t operator()(const FaceVertex& vertex) const
                {
                    size_t hash = std::hash<int>{}(vertex.position);
                    hash ^= std::hash<int>{}(vertex.texCoord) + 0x9e3779b9u + (hash << 6) + (hash >> 2);
                    hash ^= std::hash<int>{}(vertex.normal) + 0x9e3779b9u + (hash << 6) + (hash >> 2);
                    return hash;
                }
            };

            bool ParseInteger(const std::string& value, int& result)
            {
                if (value.empty()) return false;

                const char* begin = value.data();
                const char* end = begin + value.size();
                const auto [pointer, error] = std::from_chars(begin, end, result);
                return error == std::errc() && pointer == end;
            }

            FaceVertex ParseFaceVertex(const std::string& token, const std::string& filePath)
            {
                FaceVertex faceVertex;
                std::stringstream stream(token);
                std::string segment;

                std::getline(stream, segment, '/');
                if (!segment.empty() && !ParseInteger(segment, faceVertex.position))
                    throw std::runtime_error("Invalid position index in model: " + filePath);

                if (std::getline(stream, segment, '/') && !segment.empty() && !ParseInteger(segment, faceVertex.texCoord))
                    throw std::runtime_error("Invalid texture coordinate index in model: " + filePath);

                if (std::getline(stream, segment, '/') && !segment.empty() && !ParseInteger(segment, faceVertex.normal))
                    throw std::runtime_error("Invalid normal index in model: " + filePath);

                return faceVertex;
            }

            int ResolveIndex(int index, size_t count)
            {
                if (index > 0) return index - 1;
                if (index < 0) return static_cast<int>(count) + index;
                return -1;
            }

            void ResolveFaceVertex(FaceVertex& faceVertex,
                                   size_t positionCount,
                                   size_t texCoordCount,
                                   size_t normalCount,
                                   const std::string& filePath)
            {
                faceVertex.position = ResolveIndex(faceVertex.position, positionCount);
                faceVertex.texCoord = ResolveIndex(faceVertex.texCoord, texCoordCount);
                faceVertex.normal = ResolveIndex(faceVertex.normal, normalCount);

                if (faceVertex.position < 0 || static_cast<size_t>(faceVertex.position) >= positionCount)
                    throw std::runtime_error("Invalid position index in model: " + filePath);

                if (faceVertex.texCoord >= 0 && static_cast<size_t>(faceVertex.texCoord) >= texCoordCount)
                    throw std::runtime_error("Invalid texture coordinate index in model: " + filePath);

                if (faceVertex.normal >= 0 && static_cast<size_t>(faceVertex.normal) >= normalCount)
                    throw std::runtime_error("Invalid normal index in model: " + filePath);
            }

            glm::vec3 CalculateFaceNormal(const glm::vec3& first,
                                          const glm::vec3& second,
                                          const glm::vec3& third)
            {
                return glm::cross(second - first, third - first);
            }
        }

        ModelData ResourceManager::LoadModel(const std::string &filePath)
        {
            std::ifstream file(filePath);
            if (!file.is_open())
                throw std::runtime_error("Failed to open model: " + filePath);

            std::vector<glm::vec3> positions;
            std::vector<glm::vec2> texCoords;
            std::vector<glm::vec3> normals;

            ModelData model;
            std::unordered_map<FaceVertex, uint32_t, FaceVertexHash> vertexCache;

            std::string line;
            while (std::getline(file, line))
            {
                std::stringstream stream(line);
                std::string prefix;
                stream >> prefix;

                if (prefix == "v")
                {
                    glm::vec3 position;
                    if (!(stream >> position.x >> position.y >> position.z))
                        throw std::runtime_error("Invalid vertex position in model: " + filePath);
                    positions.push_back(position);
                }
                else if (prefix == "vt")
                {
                    glm::vec2 texCoord(0.0f);
                    if (!(stream >> texCoord.x))
                        throw std::runtime_error("Invalid texture coordinate in model: " + filePath);
                    if (!(stream >> texCoord.y))
                        texCoord.y = 0.0f;
                    texCoords.push_back(texCoord);
                }
                else if (prefix == "vn")
                {
                    glm::vec3 normal;
                    if (!(stream >> normal.x >> normal.y >> normal.z))
                        throw std::runtime_error("Invalid vertex normal in model: " + filePath);
                    normals.push_back(normal);
                }
                else if (prefix == "f")
                {
                    std::vector<FaceVertex> face;
                    std::string token;
                    while (stream >> token)
                    {
                        if (!token.empty() && token.front() == '#')
                            break;
                        face.push_back(ParseFaceVertex(token, filePath));
                    }

                    if (face.size() < 3)
                        continue;

                    for (size_t index = 1; index + 1 < face.size(); ++index)
                    {
                        FaceVertex triangle[3] = { face[0], face[index], face[index + 1] };

                        for (FaceVertex& faceVertex : triangle)
                            ResolveFaceVertex(faceVertex, positions.size(), texCoords.size(), normals.size(), filePath);

                        const glm::vec3 cross = CalculateFaceNormal(
                            positions[triangle[0].position],
                            positions[triangle[1].position],
                            positions[triangle[2].position]);

                        const float areaSquared = glm::dot(cross, cross);
                        if (areaSquared < 1e-20f)
                            continue;

                        const glm::vec3 faceNormal = cross * glm::inversesqrt(areaSquared);

                        for (const FaceVertex& faceVertex : triangle)
                        {
                            const auto [it, inserted] = vertexCache.try_emplace(
                                faceVertex, static_cast<uint32_t>(model.vertices.size()));

                            if (inserted)
                            {
                                Vertex vertex;
                                vertex.position = positions[faceVertex.position];
                                vertex.color = glm::vec3(1.0f);
                                vertex.uv = faceVertex.texCoord >= 0
                                    ? texCoords[faceVertex.texCoord]
                                    : glm::vec2(0.0f);

                                glm::vec3 normal = faceVertex.normal >= 0
                                    ? normals[faceVertex.normal]
                                    : faceNormal;
                                if (glm::dot(normal, normal) < 1e-12f)
                                    normal = faceNormal;
                                vertex.normal = normal;

                                model.vertices.push_back(vertex);
                            }
                            else if (faceVertex.normal < 0)
                            {
                                model.vertices[it->second].normal += faceNormal;
                            }

                            model.indices.push_back(it->second);
                        }
                    }
                }
            }

            if (model.vertices.empty() || model.indices.empty())
                throw std::runtime_error("Model contains no geometry: " + filePath);

            for (Vertex& vertex : model.vertices)
            {
                const float lengthSquared = glm::dot(vertex.normal, vertex.normal);
                if (lengthSquared < 1e-12f)
                {
                    vertex.normal = glm::vec3(0.0f, 1.0f, 0.0f);
                    continue;
                }

                vertex.normal *= glm::inversesqrt(lengthSquared);
            }

            return model;
        }

        TextureData ResourceManager::LoadTexture(const std::string& filePath, int desiredChannels, bool flipVertically)
        {
            if (filePath.empty())
                throw std::runtime_error("Cannot load a texture from an empty file path");
            if (desiredChannels < 0 || desiredChannels > 4)
                throw std::runtime_error("Texture channel count must be between 0 and 4");

            int width = 0;
            int height = 0;
            int channels = 0;

            stbi_set_flip_vertically_on_load(flipVertically ? 1 : 0);
            stbi_uc* loadedPixels = stbi_load(filePath.c_str(), &width, &height, &channels, desiredChannels);
            stbi_set_flip_vertically_on_load(0);

            if (!loadedPixels)
            {
                const char* reason = stbi_failure_reason();
                throw std::runtime_error("Failed to load texture '" + filePath + "': " + (reason ? reason : "unknown error"));
            }

            if (width <= 0 || height <= 0)
            {
                stbi_image_free(loadedPixels);
                throw std::runtime_error("Loaded texture '" + filePath + "' has invalid dimensions");
            }

            const int actualChannels = desiredChannels > 0 ? desiredChannels : channels;
            if (actualChannels <= 0)
            {
                stbi_image_free(loadedPixels);
                throw std::runtime_error("Loaded texture '" + filePath + "' has no channels");
            }

            TextureData data;
            data.width = static_cast<uint32_t>(width);
            data.height = static_cast<uint32_t>(height);
            data.channels = static_cast<uint32_t>(actualChannels);
            data.rowPitch = data.width * data.channels;

            const size_t byteCount = static_cast<size_t>(data.rowPitch) * static_cast<size_t>(data.height);
            data.pixels.resize(byteCount);
            std::memcpy(data.pixels.data(), loadedPixels, byteCount);

            stbi_image_free(loadedPixels);

            return data;
        }
    }
}
