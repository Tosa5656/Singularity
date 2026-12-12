#include "singularity/utils/resources.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstring>
#include <fstream>
#include <functional>
#include <limits>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

#include <dr_mp3.h>
#include <dr_wav.h>
#include <stb_image.h>
#include <stb_vorbis.h>

#include "singularity/audio/audio_clip.h"
#include "singularity/utils/logger.h"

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

            std::vector<uint8_t> ReadShaderSourceFile(const std::string& filePath)
            {
                std::ifstream file(filePath, std::ios::binary | std::ios::ate);
                if (!file.is_open())
                    throw std::runtime_error("Failed to open shader source: " + filePath);

                const std::streamoff fileSize = file.tellg();
                if (fileSize <= 0)
                    throw std::runtime_error("Shader source is empty: " + filePath);

                std::vector<uint8_t> contents(static_cast<size_t>(fileSize));
                file.seekg(0, std::ios::beg);
                if (!file.read(reinterpret_cast<char*>(contents.data()), fileSize))
                    throw std::runtime_error("Failed to read shader source: " + filePath);

                return contents;
            }

            std::string LowercaseExtension(const std::string& filePath)
            {
                const size_t dot = filePath.find_last_of('.');
                if (dot == std::string::npos || dot + 1 >= filePath.size())
                    return {};

                std::string extension = filePath.substr(dot + 1);
                std::transform(extension.begin(), extension.end(), extension.begin(),
                    [](unsigned char character)
                    {
                        return static_cast<char>(std::tolower(character));
                    });
                return extension;
            }

            std::size_t CheckedSampleCount(std::uint64_t frameCount, std::uint32_t channels,
                                           const std::string& filePath)
            {
                if (frameCount == 0 || channels == 0)
                    throw std::runtime_error("Audio file contains no samples: " + filePath);
                if (frameCount > std::numeric_limits<std::size_t>::max() / channels)
                    throw std::runtime_error("Audio file is too large: " + filePath);

                return static_cast<std::size_t>(frameCount) * channels;
            }

            std::shared_ptr<Audio::AudioClip> DecodeAudioFile(const std::string& filePath,
                                                              const std::string& extension)
            {
                auto clip = std::make_shared<Audio::AudioClip>();

                if (extension == "wav")
                {
                    drwav wav{};
                    if (!drwav_init_file(&wav, filePath.c_str(), nullptr))
                        throw std::runtime_error("Failed to open audio file: " + filePath);

                    try
                    {
                        clip->sampleRate = wav.sampleRate;
                        clip->channels = wav.channels;
                        clip->samples.resize(
                            CheckedSampleCount(wav.totalPCMFrameCount, wav.channels, filePath));
                        const drwav_uint64 framesRead = drwav_read_pcm_frames_s16(
                            &wav, wav.totalPCMFrameCount, clip->samples.data());
                        clip->samples.resize(
                            CheckedSampleCount(framesRead, wav.channels, filePath));
                    }
                    catch (...)
                    {
                        drwav_uninit(&wav);
                        throw;
                    }

                    drwav_uninit(&wav);
                }
                else if (extension == "mp3")
                {
                    drmp3 mp3{};
                    if (!drmp3_init_file(&mp3, filePath.c_str(), nullptr))
                        throw std::runtime_error("Failed to open audio file: " + filePath);

                    try
                    {
                        clip->sampleRate = mp3.sampleRate;
                        clip->channels = mp3.channels;
                        const drmp3_uint64 frameCount = drmp3_get_pcm_frame_count(&mp3);
                        clip->samples.resize(
                            CheckedSampleCount(frameCount, mp3.channels, filePath));
                        const drmp3_uint64 framesRead = drmp3_read_pcm_frames_s16(
                            &mp3, frameCount, clip->samples.data());
                        clip->samples.resize(
                            CheckedSampleCount(framesRead, mp3.channels, filePath));
                    }
                    catch (...)
                    {
                        drmp3_uninit(&mp3);
                        throw;
                    }

                    drmp3_uninit(&mp3);
                }
                else if (extension == "ogg")
                {
                    int error = 0;
                    stb_vorbis* vorbis = stb_vorbis_open_filename(filePath.c_str(), &error, nullptr);
                    if (!vorbis)
                        throw std::runtime_error("Failed to open audio file: " + filePath);
                    if (error != VORBIS__no_error)
                    {
                        stb_vorbis_close(vorbis);
                        throw std::runtime_error("Failed to open audio file: " + filePath);
                    }

                    try
                    {
                        const stb_vorbis_info info = stb_vorbis_get_info(vorbis);
                        const unsigned int frameCount =
                            stb_vorbis_stream_length_in_samples(vorbis);
                        const std::size_t sampleCount =
                            CheckedSampleCount(frameCount, info.channels, filePath);
                        if (sampleCount > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                            throw std::runtime_error("Audio file is too large: " + filePath);

                        clip->sampleRate = info.sample_rate;
                        clip->channels = info.channels;
                        clip->samples.resize(sampleCount);
                        const int framesRead = stb_vorbis_get_samples_short_interleaved(
                            vorbis, info.channels, clip->samples.data(),
                            static_cast<int>(sampleCount));
                        if (framesRead < 0)
                            throw std::runtime_error("Failed to decode audio file: " + filePath);
                        clip->samples.resize(
                            CheckedSampleCount(framesRead, info.channels, filePath));
                    }
                    catch (...)
                    {
                        stb_vorbis_close(vorbis);
                        throw;
                    }

                    stb_vorbis_close(vorbis);
                }
                else
                {
                    throw std::runtime_error(
                        "Unsupported audio format '" + extension + "': " + filePath);
                }

                clip->assetId = HashAssetPath(filePath);
                clip->sourcePath = filePath;
                if (!clip->IsValid())
                    throw std::runtime_error("Audio file contains no samples: " + filePath);

                std::ostringstream message;
                message << "Loaded audio clip \"" << filePath << "\" ("
                        << clip->sampleRate << " Hz, " << clip->channels
                        << " channel(s), " << clip->GetDuration() << " s, "
                        << clip->GetFrameCount() << " frames)";
                Utils::Logger::LogInfo("Audio", message.str());

                return clip;
            }

            std::mutex& AudioClipMutex()
            {
                static std::mutex mutex;
                return mutex;
            }

            std::unordered_map<AssetId, std::shared_ptr<const Audio::AudioClip>>& AudioClipCache()
            {
                static std::unordered_map<AssetId, std::shared_ptr<const Audio::AudioClip>> cache;
                return cache;
            }
        }

        ShaderPackReader ResourceManager::LoadShaderPack(const std::string& filePath)
        {
            ShaderPackReader reader;
            if (!reader.LoadFromFile(filePath))
                throw std::runtime_error("Failed to load shader pack: " + filePath);

            return reader;
        }

        std::shared_ptr<const Audio::AudioClip> ResourceManager::LoadAudioClip(
            const std::string& filePath)
        {
            if (filePath.empty())
            {
                Utils::Logger::LogError("Audio", "Cannot load an audio clip from an empty file path", Utils::LoggerErrorType::NonCritical);
                throw std::runtime_error("Cannot load an audio clip from an empty file path");
            }

            const AssetId assetId = HashAssetPath(filePath);
            if (assetId == kInvalidAssetId)
            {
                Utils::Logger::LogError("Audio", "Cannot load an audio clip from an invalid file path", Utils::LoggerErrorType::NonCritical);
                throw std::runtime_error("Cannot load an audio clip from an invalid file path");
            }

            std::lock_guard lock(AudioClipMutex());
            auto& cache = AudioClipCache();
            if (const auto existing = cache.find(assetId); existing != cache.end())
                return existing->second;

            std::shared_ptr<Audio::AudioClip> clip;
            try
            {
                clip = DecodeAudioFile(filePath, LowercaseExtension(filePath));
            }
            catch (const std::exception& error)
            {
                Utils::Logger::LogError("Audio", error.what(), Utils::LoggerErrorType::NonCritical);
                throw;
            }

            cache.emplace(assetId, clip);
            return clip;
        }

        std::shared_ptr<const Audio::AudioClip> ResourceManager::FindAudioClip(AssetId assetId)
        {
            if (assetId == kInvalidAssetId)
                return nullptr;

            std::lock_guard lock(AudioClipMutex());
            const auto& cache = AudioClipCache();
            const auto it = cache.find(assetId);
            return it == cache.end() ? nullptr : it->second;
        }

        std::vector<std::shared_ptr<const Audio::AudioClip>> ResourceManager::GetAudioClips()
        {
            std::lock_guard lock(AudioClipMutex());
            std::vector<std::shared_ptr<const Audio::AudioClip>> clips;
            clips.reserve(AudioClipCache().size());
            for (const auto& [assetId, clip] : AudioClipCache())
            {
                if (clip)
                    clips.push_back(clip);
            }

            std::sort(clips.begin(), clips.end(),
                [](const std::shared_ptr<const Audio::AudioClip>& left,
                   const std::shared_ptr<const Audio::AudioClip>& right)
                {
                    return left->sourcePath < right->sourcePath;
                });
            return clips;
        }

        bool ResourceManager::ReloadAudioClip(const std::string& filePath)
        {
            if (filePath.empty())
            {
                Utils::Logger::LogError("Audio", "Cannot reload an audio clip from an empty file path", Utils::LoggerErrorType::NonCritical);
                return false;
            }

            try
            {
                auto clip = DecodeAudioFile(filePath, LowercaseExtension(filePath));
                std::lock_guard lock(AudioClipMutex());
                AudioClipCache()[clip->assetId] = clip;
                Utils::Logger::LogInfo("Audio", "Reloaded audio clip \"" + filePath + "\"");
                return true;
            }
            catch (const std::exception& error)
            {
                Utils::Logger::LogError("Audio", error.what(), Utils::LoggerErrorType::NonCritical);
                return false;
            }
        }

        void ResourceManager::ClearAudioClipCache()
        {
            std::lock_guard lock(AudioClipMutex());
            const std::size_t count = AudioClipCache().size();
            AudioClipCache().clear();
            Utils::Logger::LogInfo("Audio", "Cleared " + std::to_string(count) + " cached audio clip(s)");
        }

        ShaderPackWriter ResourceManager::CreateShaderPack(const std::vector<ShaderPackSource>& sources)
        {
            ShaderPackWriter writer;

            for (const ShaderPackSource& source : sources)
            {
                if (source.api == ShaderAPI::Unknown)
                    throw std::runtime_error("Shader pack source has an unknown API: " + source.filePath);
                if (source.stage == ShaderStage::Unknown)
                    throw std::runtime_error("Shader pack source has an unknown stage: " + source.filePath);
                if (source.filePath.empty())
                    throw std::runtime_error("Shader pack source has an empty file path");

                const std::vector<uint8_t> contents = ReadShaderSourceFile(source.filePath);
                if (source.format == ShaderSourceFormat::Binary)
                {
                    writer.AddBinary(
                        source.api,
                        source.stage,
                        contents.data(),
                        contents.size(),
                        source.variantHash);
                }
                else
                {
                    const std::string_view text(
                        reinterpret_cast<const char*>(contents.data()),
                        contents.size());
                    writer.AddText(source.api, source.stage, text, source.variantHash);
                }
            }

            return writer;
        }

        bool ResourceManager::CreateShaderPack(
            const std::string& filePath,
            const std::vector<ShaderPackSource>& sources)
        {
            return CreateShaderPack(sources).SaveToFile(filePath);
        }

        void ShaderPackWriter::AddBinary(
            ShaderAPI api,
            ShaderStage stage,
            const void* data,
            size_t sizeInBytes,
            uint32_t variantHash)
        {
            if (!data || sizeInBytes == 0)
                return;

            if (sizeInBytes > std::numeric_limits<uint32_t>::max())
                throw std::runtime_error("Shader binary is too large for a shader pack");

            const size_t padding = (4 - (m_dataBlob.size() % 4)) % 4;
            m_dataBlob.insert(m_dataBlob.end(), padding, 0);

            if (m_dataBlob.size() > std::numeric_limits<uint32_t>::max() - sizeInBytes)
                throw std::runtime_error("Shader pack data exceeds the 32-bit offset limit");

            ShaderPackEntry entry{};
            entry.api = api;
            entry.stage = stage;
            entry.offset = static_cast<uint32_t>(m_dataBlob.size());
            entry.size = static_cast<uint32_t>(sizeInBytes);
            entry.reserved = variantHash;

            m_entries.push_back(entry);

            const auto* bytePtr = static_cast<const uint8_t*>(data);
            m_dataBlob.insert(m_dataBlob.end(), bytePtr, bytePtr + sizeInBytes);
        }

        void ShaderPackWriter::AddText(
            ShaderAPI api,
            ShaderStage stage,
            std::string_view sourceCode,
            uint32_t variantHash)
        {
            const std::string terminated(sourceCode);
            AddBinary(api, stage, terminated.c_str(), terminated.size() + 1, variantHash);
        }

        void ShaderPackWriter::AddSpirv(
            ShaderAPI api,
            ShaderStage stage,
            const std::vector<uint32_t>& spirv,
            uint32_t variantHash)
        {
            AddBinary(api, stage, spirv.data(), spirv.size() * sizeof(uint32_t), variantHash);
        }

        bool ShaderPackWriter::SaveToFile(const std::string& filePath) const
        {
            if (m_entries.size() > std::numeric_limits<uint32_t>::max())
                return false;

            std::ofstream file(filePath, std::ios::binary);
            if (!file.is_open())
                return false;

            ShaderPackHeader header{};
            header.entryCount = static_cast<uint32_t>(m_entries.size());

            const size_t dataStartOffset =
                sizeof(ShaderPackHeader) + m_entries.size() * sizeof(ShaderPackEntry);
            if (dataStartOffset > std::numeric_limits<uint32_t>::max())
                return false;

            file.write(reinterpret_cast<const char*>(&header), sizeof(header));

            for (ShaderPackEntry entry : m_entries)
            {
                entry.offset += static_cast<uint32_t>(dataStartOffset);
                file.write(reinterpret_cast<const char*>(&entry), sizeof(entry));
            }

            if (!m_dataBlob.empty())
            {
                file.write(
                    reinterpret_cast<const char*>(m_dataBlob.data()),
                    static_cast<std::streamsize>(m_dataBlob.size()));
            }

            return file.good();
        }

        bool ShaderPackReader::LoadFromFile(const std::string& filePath)
        {
            m_buffer.clear();
            m_entryCount = 0;

            std::ifstream file(filePath, std::ios::binary | std::ios::ate);
            if (!file.is_open())
                return false;

            const std::streamsize fileSize = file.tellg();
            if (fileSize < static_cast<std::streamsize>(sizeof(ShaderPackHeader)))
                return false;

            file.seekg(0, std::ios::beg);
            m_buffer.resize(static_cast<size_t>(fileSize));
            if (!file.read(reinterpret_cast<char*>(m_buffer.data()), fileSize))
            {
                m_buffer.clear();
                return false;
            }

            const auto* header = reinterpret_cast<const ShaderPackHeader*>(m_buffer.data());
            if (header->magic != SINGULARITY_SHADER_PACK_MAGIC
                || header->version != SINGULARITY_SHADER_PACK_VERSION)
            {
                m_buffer.clear();
                return false;
            }

            const size_t tableEnd =
                sizeof(ShaderPackHeader) + static_cast<size_t>(header->entryCount) * sizeof(ShaderPackEntry);
            if (tableEnd > m_buffer.size())
            {
                m_buffer.clear();
                return false;
            }

            m_entryCount = header->entryCount;
            return true;
        }

        std::optional<ShaderBlobView> ShaderPackReader::GetShader(
            ShaderAPI api,
            ShaderStage stage,
            uint32_t variantHash) const
        {
            if (m_buffer.empty())
                return std::nullopt;

            const auto* entries = reinterpret_cast<const ShaderPackEntry*>(
                m_buffer.data() + sizeof(ShaderPackHeader));

            for (uint32_t i = 0; i < m_entryCount; ++i)
            {
                const ShaderPackEntry& entry = entries[i];
                if (entry.api != api || entry.stage != stage || entry.reserved != variantHash)
                    continue;

                if (entry.offset > m_buffer.size() || entry.size > m_buffer.size() - entry.offset)
                    return std::nullopt;

                return ShaderBlobView{m_buffer.data() + entry.offset, entry.size};
            }

            return std::nullopt;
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