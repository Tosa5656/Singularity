#ifdef SINGULARITY_ENABLE_DEBUG
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#elif defined(__linux__)
#include <unistd.h>
#elif defined(__APPLE__)
#include <mach/mach.h>
#endif

#include "singularity/debug/debug.h"
#include "property_editor.h"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>

#include <imgui.h>
#include <imgui_impl_sdl3.h>

#ifdef SINGULARITY_ENABLE_OPENGL
#include <imgui_impl_opengl3.h>
#endif

#ifdef SINGULARITY_ENABLE_VULKAN
#include <imgui_impl_vulkan.h>
#endif

#include "singularity/graphics/render.h"
#include "singularity/graphics/rendertarget.h"
#include "singularity/graphics/render_queue.h"
#include "singularity/graphics/window.h"
#include "singularity/components/component.h"
#include "singularity/components/mesh.h"
#include "singularity/components/material.h"
#include "singularity/audio/audio_clip.h"
#include "singularity/scene/scene.h"
#include "singularity/reflection/registration.h"
#include "singularity/utils/logger.h"
#include "singularity/utils/resources.h"

namespace Singularity
{
    namespace
    {
        std::string DefaultLayoutPath(const std::string& title)
        {
            std::string path = "debug_";
            bool previousUnderscore = false;
            for (const char character : title)
            {
                const unsigned char byte = static_cast<unsigned char>(character);
                if (std::isalnum(byte) != 0)
                {
                    path += character;
                    previousUnderscore = false;
                }
                else if (!previousUnderscore)
                {
                    path += '_';
                    previousUnderscore = true;
                }
            }
            path += ".ini";
            return path;
        }

        std::string ToLower(std::string_view text)
        {
            std::string result(text);
            std::transform(result.begin(), result.end(), result.begin(),
                [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
            return result;
        }

        std::string ToSingleLine(std::string_view text)
        {
            std::string result(text);
            for (char& character : result)
            {
                if (character == '\n' || character == '\r' || character == '\t')
                    character = ' ';
            }
            return result;
        }

        std::string FormatBytes(std::uint64_t bytes)
        {
            constexpr const char* kUnits[] = { "B", "KB", "MB", "GB", "TB" };
            double value = static_cast<double>(bytes);
            int unit = 0;
            while (value >= 1024.0 && unit < 4)
            {
                value /= 1024.0;
                ++unit;
            }

            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "%.2f %s", value, kUnits[unit]);
            return buffer;
        }

        std::string FormatCount(std::uint64_t value)
        {
            std::string text = std::to_string(value);
            const std::ptrdiff_t length = static_cast<std::ptrdiff_t>(text.size());
            for (std::ptrdiff_t index = length - 3; index > 0; index -= 3)
                text.insert(static_cast<size_t>(index), " ");
            return text;
        }

#if defined(_WIN32)
        using GetProcessMemoryInfoProc = BOOL(WINAPI*)(
            HANDLE, PPROCESS_MEMORY_COUNTERS, DWORD);

        GetProcessMemoryInfoProc LoadProcessMemoryInfoProcedure(HMODULE module, const char* name)
        {
            FARPROC address = module ? GetProcAddress(module, name) : nullptr;
            GetProcessMemoryInfoProc procedure = nullptr;
            static_assert(sizeof(procedure) == sizeof(address));
            std::memcpy(&procedure, &address, sizeof(procedure));
            return procedure;
        }

        GetProcessMemoryInfoProc ResolveProcessMemoryInfo()
        {
            if (GetProcessMemoryInfoProc procedure = LoadProcessMemoryInfoProcedure(
                    GetModuleHandleW(L"kernel32.dll"), "K32GetProcessMemoryInfo"))
                return procedure;
            return LoadProcessMemoryInfoProcedure(
                LoadLibraryW(L"psapi.dll"), "GetProcessMemoryInfo");
        }
#endif

        std::uint64_t QueryProcessMemoryBytes()
        {
#if defined(_WIN32)
            PROCESS_MEMORY_COUNTERS_EX counters{};
            static const GetProcessMemoryInfoProc getProcessMemoryInfo = ResolveProcessMemoryInfo();
            if (getProcessMemoryInfo &&
                getProcessMemoryInfo(
                    GetCurrentProcess(),
                    reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                    sizeof(counters)))
                return static_cast<std::uint64_t>(counters.WorkingSetSize);
            return 0;
#elif defined(__linux__)
            std::ifstream statm("/proc/self/statm");
            std::uint64_t totalPages = 0;
            std::uint64_t residentPages = 0;
            if (statm >> totalPages >> residentPages)
                return residentPages * static_cast<std::uint64_t>(sysconf(_SC_PAGESIZE));
            return 0;
#elif defined(__APPLE__)
            mach_task_basic_info info{};
            mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
            if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO,
                    reinterpret_cast<task_info_t>(&info), &count) == KERN_SUCCESS)
                return static_cast<std::uint64_t>(info.resident_size);
            return 0;
#else
            return 0;
#endif
        }

        ImU32 LogLevelColor(const std::string& level)
        {
            if (level == "WARNING")
                return IM_COL32(224, 178, 72, 255);
            if (level == "ERROR")
                return IM_COL32(235, 96, 96, 255);
            if (level == "CRITICAL ERROR")
                return IM_COL32(255, 70, 150, 255);
            return IM_COL32(180, 206, 230, 255);
        }

        int LogLevelRank(const std::string& level)
        {
            if (level == "WARNING")
                return 1;
            if (level == "ERROR")
                return 2;
            if (level == "CRITICAL ERROR")
                return 3;
            return 0;
        }

        std::string RenderQueueName(std::uint32_t queue)
        {
            switch (queue)
            {
            case kBackgroundQueue:
                return "Background";
            case kGeometryQueue:
                return "Geometry";
            case kAlphaTestQueue:
                return "AlphaTest";
            case kTransparentQueue:
                return "Transparent";
            case kOverlayQueue:
                return "Overlay";
            default:
                return "Custom (" + std::to_string(queue) + ")";
            }
        }

        std::string FormatAssetId(AssetId id)
        {
            char buffer[32];
            std::snprintf(buffer, sizeof(buffer), "0x%016llX",
                static_cast<unsigned long long>(id));
            return buffer;
        }

        std::string FormatVariant(std::uint32_t variant)
        {
            char buffer[16];
            std::snprintf(buffer, sizeof(buffer), "0x%08X", variant);
            return buffer;
        }

        std::uint64_t MeshMemoryBytes(const Components::Mesh& mesh)
        {
            return static_cast<std::uint64_t>(mesh.GetVertices().size()) * sizeof(Vertex) +
                static_cast<std::uint64_t>(mesh.GetIndices().size()) * sizeof(std::uint32_t);
        }

        std::string FormatFloatValue(float value, int precision = 3)
        {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "%.*f", precision, static_cast<double>(value));
            return buffer;
        }

        template<typename T>
        int CompareValues(const T& left, const T& right)
        {
            if (left < right)
                return -1;
            if (right < left)
                return 1;
            return 0;
        }

        template<typename T, typename Compare>
        void ApplyTableSort(ImGuiTableSortSpecs* sortSpecs, std::vector<T>& entries, Compare compare)
        {
            if (!sortSpecs || sortSpecs->SpecsCount == 0)
                return;

            std::stable_sort(entries.begin(), entries.end(),
                [&](const T& left, const T& right)
                {
                    for (int index = 0; index < sortSpecs->SpecsCount; ++index)
                    {
                        const ImGuiTableColumnSortSpecs& spec = sortSpecs->Specs[index];
                        const int result = compare(left, right, spec.ColumnIndex);
                        if (result != 0)
                        {
                            return spec.SortDirection == ImGuiSortDirection_Descending
                                ? result > 0
                                : result < 0;
                        }
                    }
                    return false;
                });
        }

        template<typename Stamp>
        bool RefreshFileStamp(const std::string& path, Stamp& stamp, bool& changed)
        {
            changed = false;

            std::error_code error;
            const std::filesystem::file_time_type writeTime =
                std::filesystem::last_write_time(path, error);
            if (error)
            {
                stamp.initialized = true;
                stamp.missing = true;
                return false;
            }

            const std::uintmax_t size = std::filesystem::file_size(path, error);
            const std::uintmax_t resolvedSize = error ? 0 : size;

            if (!stamp.initialized)
            {
                stamp.writeTime = writeTime;
                stamp.size = resolvedSize;
                stamp.initialized = true;
                stamp.missing = false;
                return true;
            }

            changed = stamp.missing || stamp.writeTime != writeTime || stamp.size != resolvedSize;
            stamp.writeTime = writeTime;
            stamp.size = resolvedSize;
            stamp.missing = false;
            return true;
        }

        void DrawLoggerText(std::string_view text, const std::string& loweredQuery)
        {
            const ImVec2 origin = ImGui::GetCursorScreenPos();
            const float lineHeight = ImGui::GetTextLineHeight();
            const float width = ImGui::GetContentRegionAvail().x;
            if (width <= 0.0f)
                return;

            ImGui::PushClipRect(origin, ImVec2(origin.x + width, origin.y + lineHeight), true);
            ImGui::TextUnformatted(text.data(), text.data() + text.size());

            if (!loweredQuery.empty())
            {
                const std::string lowered = ToLower(text);
                ImDrawList* drawList = ImGui::GetWindowDrawList();
                size_t offset = 0;
                while ((offset = lowered.find(loweredQuery, offset)) != std::string::npos)
                {
                    const float start = ImGui::CalcTextSize(text.data(), text.data() + offset).x;
                    const float end = ImGui::CalcTextSize(
                        text.data(), text.data() + offset + loweredQuery.size()).x;
                    drawList->AddRectFilled(
                        ImVec2(origin.x + start, origin.y),
                        ImVec2(origin.x + end, origin.y + lineHeight),
                        IM_COL32(255, 190, 70, 80));
                    offset += loweredQuery.size();
                }
            }

            ImGui::PopClipRect();
        }
    }

    struct Debug::Impl
    {
        struct TargetTexture
        {
            void* imageView = nullptr;
            std::uint64_t descriptorSet = 0;
        };

        struct LoggerState
        {
            std::vector<Utils::LogEntry> entries;
            std::vector<std::string> senders;
            std::string sender;
            std::uint64_t version = 0;
            char search[256] = {};
            bool showInfo = true;
            bool showWarning = true;
            bool showError = true;
            bool showCritical = true;
            bool autoScroll = true;
        };

        struct PerformanceState
        {
            std::vector<float> frameTimeHistory;
            std::vector<float> renderTimeHistory;
            float smoothedFrameTimeMs = 0.0f;
            float smoothedRenderTimeMs = 0.0f;
            std::uint64_t memoryBytes = 0;
            std::uint64_t peakMemoryBytes = 0;
            float memoryRefreshTimer = 0.0f;
            int lastHistoryFrame = 0;
            bool historyInitialized = false;
        };

        struct ResourceBrowserState
        {
            char search[256] = {};
            std::uint32_t selectedMesh = 0;
            std::uint32_t selectedMaterial = 0;
            std::string selectedTexture;
            std::uint64_t selectedShader = 0;
            bool shaderSelected = false;
            AssetId selectedAudioClip = kInvalidAssetId;
        };

        struct FileStamp
        {
            std::filesystem::file_time_type writeTime{};
            std::uintmax_t size = 0;
            bool initialized = false;
            bool missing = false;
        };

        struct HotReloadState
        {
            bool enabled = true;
            bool forceReloadAll = false;
            float pollInterval = 0.5f;
            float timer = 0.0f;
            std::unordered_map<std::string, FileStamp> meshFiles;
            std::unordered_map<std::string, FileStamp> textureFiles;
            std::unordered_map<std::string, FileStamp> audioFiles;
            FileStamp shaderPack;
            std::string lastEvent;
            std::uint64_t reloadCount = 0;
        };

        ImGuiContext* context = nullptr;
        Window* window = nullptr;
        RenderPipeline* pipeline = nullptr;
        RenderTarget* renderTarget = nullptr;
        UiCallback uiCallback;
        AssetProvider assetProvider;
        std::unordered_map<ImGuiID, ImGuiTextFilter> propertyFilters;
        LoggerState logger;
        PerformanceState performance;
        ResourceBrowserState resources;
        HotReloadState hotReload;
        GraphicsAPI api = GraphicsAPI::None;
        std::string layoutPath;
        SDL_Keycode toggleHotkey = SDLK_F1;
        SDL_Keymod toggleModifiers = SDL_KMOD_NONE;
        bool visible = true;
        bool initialized = false;
        std::unordered_map<const RenderTarget*, TargetTexture> targetTextures;
    };

    Debug::Debug()
        : m_impl(std::make_unique<Impl>())
    {
    }

    Debug::~Debug()
    {
        Shutdown();
    }

    Result<void> Debug::Init(Window& window)
    {
        if (m_impl->initialized)
            return Error(ErrorCode::InvalidArgument, "Debug UI is already initialized");

        RenderPipeline* pipeline = window.GetPipeline();
        if (!pipeline)
            return Error(ErrorCode::Failed, "Window has no render pipeline");

        ImGuiContext* context = ImGui::CreateContext();
        if (!context)
            return Error(ErrorCode::Failed, "Failed to create an ImGui context");

        ImGui::SetCurrentContext(context);

        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

        if (m_impl->layoutPath.empty())
            m_impl->layoutPath = DefaultLayoutPath(window.GetTitle());
        io.IniFilename = m_impl->layoutPath.c_str();

        ImGui::StyleColorsDark();

        m_impl->context = context;
        m_impl->window = &window;
        m_impl->pipeline = pipeline;
        m_impl->api = window.GetGraphicsAPI();
        m_impl->renderTarget = window.GetRenderTarget();

        if (!pipeline->InitDebug(*this))
        {
            ImGui::DestroyContext(context);
            m_impl->context = nullptr;
            m_impl->window = nullptr;
            m_impl->pipeline = nullptr;
            m_impl->renderTarget = nullptr;
            m_impl->api = GraphicsAPI::None;
            return Error(ErrorCode::Failed, "Failed to initialize the ImGui renderer backend");
        }

        window.SetDebug(this);
        m_impl->initialized = true;

        Utils::Logger::LogInfo("ImGui",
            "Debug UI initialized for '" + window.GetTitle() + "'");

        return Result<void>();
    }

    void Debug::Shutdown()
    {
        if (!m_impl->context)
            return;

        ImGui::SetCurrentContext(m_impl->context);

        if (m_impl->pipeline)
            m_impl->pipeline->WaitDebugIdle();

        for (auto& [target, texture] : m_impl->targetTextures)
        {
            (void)target;
#ifdef SINGULARITY_ENABLE_VULKAN
            if (texture.descriptorSet != 0)
                ImGui_ImplVulkan_RemoveTexture(
                    reinterpret_cast<VkDescriptorSet>(texture.descriptorSet));
#endif
        }
        m_impl->targetTextures.clear();

        if (m_impl->pipeline)
            m_impl->pipeline->ShutdownDebug(*this);

        if (m_impl->window)
            m_impl->window->SetDebug(nullptr);

        if (!m_impl->layoutPath.empty())
            ImGui::SaveIniSettingsToDisk(m_impl->layoutPath.c_str());

        ImGui::DestroyContext(m_impl->context);
        m_impl->context = nullptr;
        m_impl->window = nullptr;
        m_impl->pipeline = nullptr;
        m_impl->renderTarget = nullptr;
        m_impl->uiCallback = nullptr;
        m_impl->assetProvider = nullptr;
        m_impl->propertyFilters.clear();
        m_impl->api = GraphicsAPI::None;
        m_impl->initialized = false;
    }

    void Debug::SetUiCallback(UiCallback callback)
    {
        m_impl->uiCallback = std::move(callback);
    }

    void Debug::SetAssetProvider(AssetProvider provider)
    {
        m_impl->assetProvider = std::move(provider);
    }

    void Debug::SetRenderTarget(RenderTarget* renderTarget)
    {
        m_impl->renderTarget = renderTarget;
    }

    void Debug::SetVisible(bool visible)
    {
        m_impl->visible = visible;
    }

    void Debug::ToggleVisibility()
    {
        m_impl->visible = !m_impl->visible;
        Utils::Logger::LogInfo("ImGui",
            m_impl->visible ? "Debug UI shown" : "Debug UI hidden");
    }

    bool Debug::IsVisible() const
    {
        return m_impl->visible;
    }

    void Debug::SetToggleHotkey(SDL_Keycode hotkey, SDL_Keymod modifiers)
    {
        m_impl->toggleHotkey = hotkey;
        m_impl->toggleModifiers = modifiers;
    }

    void Debug::SetLayoutPath(std::string path)
    {
        m_impl->layoutPath = std::move(path);

        if (!m_impl->context)
            return;

        ImGui::SetCurrentContext(m_impl->context);
        ImGui::GetIO().IniFilename =
            m_impl->layoutPath.empty() ? nullptr : m_impl->layoutPath.c_str();
    }

    const std::string& Debug::GetLayoutPath() const
    {
        return m_impl->layoutPath;
    }

    RenderTarget* Debug::GetRenderTarget() const
    {
        return m_impl->renderTarget;
    }

    Window* Debug::GetWindow() const
    {
        return m_impl->window;
    }

    bool Debug::IsInitialized() const
    {
        return m_impl->initialized;
    }

    void Debug::ProcessEvent(const SDL_Event& event)
    {
        if (!m_impl->initialized || !m_impl->context)
            return;

        ImGui::SetCurrentContext(m_impl->context);

        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
            event.key.key == m_impl->toggleHotkey)
        {
            const SDL_Keymod modifiers = static_cast<SDL_Keymod>(event.key.mod);
            const bool matches = m_impl->toggleModifiers == SDL_KMOD_NONE
                ? (modifiers & (SDL_KMOD_CTRL | SDL_KMOD_SHIFT | SDL_KMOD_ALT | SDL_KMOD_GUI)) == 0
                : (modifiers & m_impl->toggleModifiers) == m_impl->toggleModifiers;

            if (matches)
                ToggleVisibility();
        }

        ImGui_ImplSDL3_ProcessEvent(&event);
    }

    void Debug::Frame()
    {
        if (!m_impl->initialized || !m_impl->context || !m_impl->pipeline)
            return;

        ImGui::SetCurrentContext(m_impl->context);

        ImGui_ImplSDL3_NewFrame();
        m_impl->pipeline->NewDebugFrame(*this);
        ImGui::NewFrame();

        if (m_impl->visible && m_impl->uiCallback)
            m_impl->uiCallback(*this);

        ImGui::Render();
    }

    void Debug::ShowDemoWindow()
    {
        if (!m_impl->initialized || !m_impl->context || !m_impl->visible)
            return;

        ImGui::SetCurrentContext(m_impl->context);
        ImGui::ShowDemoWindow();
    }

    void Debug::Draw(Components::Component& component)
    {
        if (!m_impl->initialized || !m_impl->context || !m_impl->visible)
            return;

        ImGui::SetCurrentContext(m_impl->context);

        const Reflection::TypeId componentTypeId = component.GetTypeId();
        const Reflection::TypeInfo* typeInfo = Reflection::TypeRegistry::Get().Find(componentTypeId);
        if (!typeInfo)
            return;

        ImGui::PushID(&component);
        if (!ImGui::CollapsingHeader(typeInfo->name, ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::PopID();
            return;
        }

        typeInfo->ForEachProperty([this, &component](const Reflection::Property& property)
        {
            DrawProperty(component, property);
        });

        ImGui::PopID();
    }

    bool Debug::DrawProperty(Components::Component& component, const Reflection::Property& requestedProperty,
        const Components::Component* defaults)
    {
        if (!m_impl->initialized || !m_impl->context || !m_impl->visible || component.IsDestroyed())
            return false;

        const Reflection::TypeInfo* type = Reflection::TypeRegistry::Get().Find(component.GetTypeId());
        const Reflection::Property* registered = type && requestedProperty.name
            ? type->FindProperty(requestedProperty.name) : nullptr;
        if (!registered || registered->type != requestedProperty.type ||
            registered->offset != requestedProperty.offset || registered->size != requestedProperty.size ||
            registered->offset > type->size || registered->size > type->size - registered->offset)
            return false;

        const Reflection::Property& property = *registered;
        if (Reflection::HasFlag(property.meta.flags, Reflection::PropertyFlags::Hidden))
            return false;

        auto value = Detail::ReadProperty(component, property);
        if (!value)
            return false;
        const Detail::PropertyValue original = *value;

        ImGui::SetCurrentContext(m_impl->context);
        ImGui::PushID(&component);
        ImGui::PushID(property.name);
        ImGui::BeginGroup();
        const bool readOnly = Reflection::HasFlag(property.meta.flags, Reflection::PropertyFlags::ReadOnly);
        ImGui::BeginDisabled(readOnly);
        ImGui::TextUnformatted(property.meta.displayName ? property.meta.displayName : property.name);

        std::vector<AssetOption> assets;
        if (property.type == Reflection::PropertyType::Asset)
        {
            const std::string_view assetType = property.meta.assetType ? property.meta.assetType : "";
            if (m_impl->assetProvider)
                assets = m_impl->assetProvider(assetType);
            else if (assetType.empty() || assetType == "Mesh")
            {
                Scene::Scene* scene = m_impl->window->GetScene();
                if (scene && Scene::Scene::IsAlive(scene))
                {
                    for (const auto& object : scene->GetGameObjects())
                    {
                        for (const auto& entry : object->GetComponents())
                        {
                            const auto* mesh = dynamic_cast<const Components::Mesh*>(entry.get());
                            if (!mesh || mesh->IsDestroyed() || mesh->GetAssetId() == kInvalidAssetId)
                                continue;
                            const AssetId id = mesh->GetAssetId();
                            const bool duplicate = std::any_of(assets.begin(), assets.end(),
                                [id](const AssetOption& option) { return option.id == id; });
                            if (!duplicate)
                                assets.push_back({ id, mesh->GetSourcePath() });
                        }
                    }
                }
            }
        }

        const float resetWidth = ImGui::CalcTextSize("Reset").x + ImGui::GetStyle().FramePadding.x * 2.0f;
        ImGui::SetNextItemWidth(std::max(1.0f, ImGui::GetContentRegionAvail().x -
            resetWidth - ImGui::GetStyle().ItemSpacing.x));
        ImGuiTextFilter& filter = m_impl->propertyFilters[ImGui::GetID("filter")];
        bool changed = Detail::DrawPropertyValue(property, *value, filter, assets);

        ImGui::SameLine();
        const bool matchingDefaults = defaults && defaults->GetTypeId() == component.GetTypeId();
        ImGui::BeginDisabled(!matchingDefaults && !type->create);
        if (ImGui::Button("Reset"))
        {
            std::unique_ptr<Components::Component> instance;
            if (!matchingDefaults && type->create)
                instance = type->create();
            const Components::Component* source = matchingDefaults ? defaults : instance.get();
            if (source)
            {
                if (const auto defaultValue = Detail::ReadProperty(*source, property))
                {
                    value = defaultValue;
                    changed = true;
                }
            }
        }
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        ImGui::EndGroup();
        if (property.meta.tooltip && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", property.meta.tooltip);
        ImGui::PopID();
        ImGui::PopID();

        return changed && !readOnly && original != *value &&
            Detail::WriteProperty(component, property, *value);
    }

    void Debug::DrawSceneHierarchy(Scene::Scene& scene)
    {
        if (!m_impl->initialized || !m_impl->context || !m_impl->visible)
            return;
        ImGui::SetCurrentContext(m_impl->context);

        ImGui::SetNextWindowSize(ImVec2(440.0f, 320.0f), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Hierarchy"))
        {
            ImGui::End();
            return;
        }

        struct HierarchyPayload
        {
            Scene::Scene* scene;
            ObjectId objectId;
        };
        std::optional<std::pair<ObjectId, ObjectId>> reparent;
        auto acceptDrop = [&](ObjectId parentId)
        {
            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("Singularity.GameObject"))
                {
                    if (payload->DataSize == sizeof(HierarchyPayload))
                    {
                        const auto& object = *static_cast<const HierarchyPayload*>(payload->Data);
                        if (object.scene == &scene)
                            reparent = std::make_pair(object.objectId, parentId);
                    }
                }
                ImGui::EndDragDropTarget();
            }
        };

        ImGui::PushID(&scene);
        ImGui::Selectable(std::format("Scene {}", scene.GetName()).c_str(), false);
        acceptDrop(kInvalidObjectId);
        std::unordered_set<ObjectId> drawn;
        std::function<void(Scene::GameObject&)> drawObject = [&](Scene::GameObject& object)
        {
            if (object.IsDestroyed() || !drawn.insert(object.GetId()).second)
                return;
            const std::string id = std::to_string(object.GetId());
            ImGui::PushID(id.c_str());
            bool active = object.IsActiveSelf();
            if (ImGui::Checkbox("##active", &active))
                object.SetActive(active);
            if (object.IsDestroyed())
            {
                ImGui::PopID();
                return;
            }
            ImGui::SameLine();
            const bool leaf = object.GetChildren().empty();
            ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen;
            if (leaf)
                flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
            if (!object.IsActive())
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            const bool open = ImGui::TreeNodeEx("##object", flags, "%s", object.GetName().c_str());
            if (!object.IsActive())
                ImGui::PopStyleColor();
            if (ImGui::BeginDragDropSource())
            {
                const HierarchyPayload payload{ &scene, object.GetId() };
                ImGui::SetDragDropPayload("Singularity.GameObject", &payload, sizeof(payload));
                ImGui::TextUnformatted(object.GetName().c_str());
                ImGui::EndDragDropSource();
            }
            acceptDrop(object.GetId());
            if (open && !leaf)
            {
                const auto children = object.GetChildren();
                for (Scene::GameObject* child : children)
                    drawObject(*child);
                ImGui::TreePop();
            }
            ImGui::PopID();
        };
        for (Scene::GameObject* root : scene.GetRootGameObjects())
            drawObject(*root);
        ImGui::PopID();

        if (reparent)
        {
            Scene::GameObject* object = scene.GetGameObjectById(reparent->first);
            Scene::GameObject* parent = scene.GetGameObjectById(reparent->second);
            if (object)
            {
                const auto result = object->SetParent(parent, true);
                if (!result)
                    Utils::Logger::LogWarning("Hierarchy", result.GetError().GetMessage());
            }
        }

        ImGui::End();
    }

    void Debug::DrawPerformance()
    {
        if (!m_impl->initialized || !m_impl->context || !m_impl->visible)
            return;
        ImGui::SetCurrentContext(m_impl->context);

        auto& state = m_impl->performance;
        const RenderPipeline* pipeline =
            m_impl->window ? m_impl->window->GetPipeline() : nullptr;
        const RenderStatistics emptyStatistics;
        const RenderStatistics& statistics = pipeline ? pipeline->GetStatistics() : emptyStatistics;

        float frameTimeMs = statistics.frameTimeMs;
        if (frameTimeMs <= 0.0f)
            frameTimeMs = ImGui::GetIO().DeltaTime * 1000.0f;
        const float renderTimeMs = statistics.renderTimeMs;

        constexpr float kSmoothing = 0.15f;
        constexpr size_t kHistorySize = 120;
        state.smoothedFrameTimeMs = state.smoothedFrameTimeMs > 0.0f
            ? state.smoothedFrameTimeMs + (frameTimeMs - state.smoothedFrameTimeMs) * kSmoothing
            : frameTimeMs;
        state.smoothedRenderTimeMs = state.smoothedRenderTimeMs > 0.0f
            ? state.smoothedRenderTimeMs + (renderTimeMs - state.smoothedRenderTimeMs) * kSmoothing
            : renderTimeMs;

        if (!state.historyInitialized || state.lastHistoryFrame != ImGui::GetFrameCount())
        {
            state.historyInitialized = true;
            state.lastHistoryFrame = ImGui::GetFrameCount();
            state.frameTimeHistory.push_back(frameTimeMs);
            state.renderTimeHistory.push_back(renderTimeMs);
            if (state.frameTimeHistory.size() > kHistorySize)
                state.frameTimeHistory.erase(state.frameTimeHistory.begin());
            if (state.renderTimeHistory.size() > kHistorySize)
                state.renderTimeHistory.erase(state.renderTimeHistory.begin());
        }

        state.memoryRefreshTimer -= ImGui::GetIO().DeltaTime;
        if (state.memoryRefreshTimer <= 0.0f)
        {
            state.memoryBytes = QueryProcessMemoryBytes();
            state.peakMemoryBytes = std::max(state.peakMemoryBytes, state.memoryBytes);
            state.memoryRefreshTimer = 0.5f;
        }

        ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(360.0f, 500.0f), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Performance"))
        {
            ImGui::End();
            return;
        }

        const float fps = state.smoothedFrameTimeMs > 0.0f
            ? 1000.0f / state.smoothedFrameTimeMs
            : 0.0f;
        const ImVec4 fpsColor = fps >= 55.0f
            ? ImVec4(0.45f, 0.85f, 0.45f, 1.0f)
            : fps >= 30.0f
                ? ImVec4(0.95f, 0.78f, 0.35f, 1.0f)
                : ImVec4(0.95f, 0.38f, 0.38f, 1.0f);

        ImGui::PushStyleColor(ImGuiCol_Text, fpsColor);
        ImGui::Text("%.1f FPS", fps);
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::TextDisabled("%.2f ms", state.smoothedFrameTimeMs);
        ImGui::SameLine();
        if (ImGui::SmallButton("Reset"))
        {
            state.frameTimeHistory.clear();
            state.renderTimeHistory.clear();
            state.smoothedFrameTimeMs = 0.0f;
            state.smoothedRenderTimeMs = 0.0f;
        }

        const auto formatMs = [](float value)
        {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "%.2f ms", value);
            return std::string(buffer);
        };

        constexpr ImGuiTableFlags metricTableFlags = ImGuiTableFlags_BordersInnerV |
            ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
        const auto metricTable = [&](const char* id)
        {
            const bool open = ImGui::BeginTable(id, 2, metricTableFlags);
            if (open)
            {
                ImGui::TableSetupColumn("Metric", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthFixed, 150.0f);
            }
            return open;
        };
        const auto metric = [](const char* label, const std::string& value)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(label);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(value.c_str());
        };

        ImGui::SeparatorText("Frame");
        if (metricTable("##performance_frame"))
        {
            metric("Frame time", formatMs(state.smoothedFrameTimeMs));
            metric("Render time", formatMs(state.smoothedRenderTimeMs));
            metric("Draw calls", FormatCount(statistics.drawCalls));
            metric("Resolution", std::to_string(statistics.width) + " x " +
                std::to_string(statistics.height));
            ImGui::EndTable();
        }

        if (!state.frameTimeHistory.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_PlotLines, fpsColor);
            ImGui::PlotLines("##frame_time_history", state.frameTimeHistory.data(),
                static_cast<int>(state.frameTimeHistory.size()), 0, nullptr,
                0.0f, 33.4f, ImVec2(-FLT_MIN, 52.0f));
            ImGui::PopStyleColor();
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Frame time history (last %zu frames)",
                    state.frameTimeHistory.size());

            ImGui::PushStyleColor(ImGuiCol_PlotLines, ImVec4(0.55f, 0.7f, 0.95f, 1.0f));
            ImGui::PlotLines("##render_time_history", state.renderTimeHistory.data(),
                static_cast<int>(state.renderTimeHistory.size()), 0, nullptr,
                0.0f, 33.4f, ImVec2(-FLT_MIN, 36.0f));
            ImGui::PopStyleColor();
        }

        ImGui::SeparatorText("Resources");
        if (metricTable("##performance_resources"))
        {
            metric("Meshes", FormatCount(statistics.meshes));
            metric("Textures", FormatCount(statistics.textures));
            metric("Shaders", FormatCount(statistics.shaders));
            metric("Vertices", FormatCount(statistics.vertices));
            metric("Indices", FormatCount(statistics.indices));
            ImGui::EndTable();
        }

        ImGui::SeparatorText("Memory");
        if (metricTable("##performance_memory"))
        {
            metric("Working set", state.memoryBytes > 0
                ? FormatBytes(state.memoryBytes)
                : std::string("unavailable"));
            metric("Peak working set", state.peakMemoryBytes > 0
                ? FormatBytes(state.peakMemoryBytes)
                : std::string("unavailable"));

            const int systemRamMb = SDL_GetSystemRAM();
            metric("System RAM", systemRamMb > 0
                ? FormatBytes(static_cast<std::uint64_t>(systemRamMb) * 1024ull * 1024ull)
                : std::string("unavailable"));
            ImGui::EndTable();
        }

        ImGui::End();
    }

    void Debug::SetWireframe(bool enabled)
    {
        if (!m_impl->initialized || !m_impl->context || !m_impl->pipeline)
            return;

        m_impl->pipeline->SetWireframe(enabled);
    }

    void Debug::DrawResourceBrowser()
    {
        if (!m_impl->initialized || !m_impl->context || !m_impl->visible)
            return;
        ImGui::SetCurrentContext(m_impl->context);

        auto& state = m_impl->resources;
        const std::vector<Components::Mesh*> meshes = Components::Mesh::GetAll();
        const std::vector<Components::Material*> materials = Components::Material::GetAll();
        const std::vector<std::shared_ptr<const Audio::AudioClip>> audioClips = Utils::ResourceManager::GetAudioClips();

        struct TextureEntry
        {
            std::string path;
            AssetId assetId = kInvalidAssetId;
            std::size_t materialCount = 0;
        };

        struct ShaderEntry
        {
            std::uint64_t key = 0;
            const Utils::ShaderPackReader* pack = nullptr;
            std::uint32_t variant = 0;
            std::size_t materialCount = 0;
        };

        std::unordered_map<std::string, std::size_t> textureUsage;
        std::unordered_map<std::uint64_t, ShaderEntry> shaderUsage;
        for (const Components::Material* material : materials)
        {
            if (!material)
                continue;

            const std::string& texturePath = material->GetTexturePath();
            if (!texturePath.empty())
                ++textureUsage[texturePath];

            const Utils::ShaderReference& shader = material->GetShader();
            ShaderEntry& entry = shaderUsage[shader.GetSortKey()];
            entry.key = shader.GetSortKey();
            entry.pack = shader.pack;
            entry.variant = shader.variantHash;
            ++entry.materialCount;
        }

        std::vector<TextureEntry> textures;
        textures.reserve(textureUsage.size());
        for (const auto& [path, count] : textureUsage)
            textures.push_back(TextureEntry{ path, HashAssetPath(path), count });
        std::sort(textures.begin(), textures.end(),
            [](const TextureEntry& left, const TextureEntry& right)
            {
                return left.path < right.path;
            });

        std::vector<ShaderEntry> shaders;
        shaders.reserve(shaderUsage.size());
        for (const auto& [key, entry] : shaderUsage)
            shaders.push_back(entry);
        std::sort(shaders.begin(), shaders.end(),
            [](const ShaderEntry& left, const ShaderEntry& right)
            {
                return left.key < right.key;
            });

        auto& hotReload = m_impl->hotReload;
        const bool forceReload = hotReload.forceReloadAll;
        hotReload.forceReloadAll = false;
        if (hotReload.enabled || forceReload)
        {
            hotReload.timer += ImGui::GetIO().DeltaTime;
            if (forceReload || hotReload.timer >= std::max(hotReload.pollInterval, 0.05f))
            {
                hotReload.timer = 0.0f;

                std::unordered_map<std::string, std::vector<Components::Mesh*>> meshGroups;
                for (Components::Mesh* mesh : meshes)
                {
                    if (mesh && !mesh->GetSourcePath().empty())
                        meshGroups[mesh->GetSourcePath()].push_back(mesh);
                }

                std::unordered_set<std::string> seenMeshes;
                for (const auto& [path, group] : meshGroups)
                {
                    seenMeshes.insert(path);
                    bool changed = false;
                    if (!RefreshFileStamp(path, hotReload.meshFiles[path], changed))
                        continue;
                    if (!forceReload && !changed)
                        continue;

                    for (Components::Mesh* mesh : group)
                    {
                        if (mesh->LoadModel(path))
                        {
                            if (mesh == group.front())
                            {
                                ++hotReload.reloadCount;
                                hotReload.lastEvent = "Mesh " + path;
                                Utils::Logger::LogInfo("Hot Reload", "Reloaded mesh '" + path + "'");
                            }
                        }
                    }
                }

                for (auto it = hotReload.meshFiles.begin(); it != hotReload.meshFiles.end();)
                {
                    if (seenMeshes.find(it->first) == seenMeshes.end())
                        it = hotReload.meshFiles.erase(it);
                    else
                        ++it;
                }

                std::unordered_set<std::string> seenTextures;
                for (const TextureEntry& entry : textures)
                {
                    seenTextures.insert(entry.path);
                    bool changed = false;
                    if (!RefreshFileStamp(entry.path, hotReload.textureFiles[entry.path], changed))
                        continue;
                    if (!forceReload && !changed)
                        continue;
                    if (!m_impl->pipeline || !m_impl->pipeline->ReloadTexture(entry.path))
                        continue;

                    ++hotReload.reloadCount;
                    hotReload.lastEvent = "Texture " + entry.path;
                    Utils::Logger::LogInfo("Hot Reload", "Reloaded texture '" + entry.path + "'");
                }

                for (auto it = hotReload.textureFiles.begin(); it != hotReload.textureFiles.end();)
                {
                    if (seenTextures.find(it->first) == seenTextures.end())
                        it = hotReload.textureFiles.erase(it);
                    else
                        ++it;
                }

                std::unordered_set<std::string> seenAudioClips;
                for (const std::shared_ptr<const Audio::AudioClip>& clip : audioClips)
                {
                    if (!clip)
                        continue;

                    const std::string& path = clip->sourcePath;
                    seenAudioClips.insert(path);
                    bool changed = false;
                    if (!RefreshFileStamp(path, hotReload.audioFiles[path], changed))
                        continue;
                    if (!forceReload && !changed)
                        continue;
                    if (!Utils::ResourceManager::ReloadAudioClip(path))
                        continue;

                    ++hotReload.reloadCount;
                    hotReload.lastEvent = "Audio clip " + path;
                }

                for (auto it = hotReload.audioFiles.begin(); it != hotReload.audioFiles.end();)
                {
                    if (seenAudioClips.find(it->first) == seenAudioClips.end())
                        it = hotReload.audioFiles.erase(it);
                    else
                        ++it;
                }

                bool shaderChanged = false;
                const char* shaderPackPath = "shaders/shaders.spk";
                if (RefreshFileStamp(shaderPackPath, hotReload.shaderPack, shaderChanged) &&
                    (forceReload || shaderChanged) && m_impl->pipeline &&
                    m_impl->pipeline->ReloadShaderPack())
                {
                    ++hotReload.reloadCount;
                    hotReload.lastEvent = "Shader pack";
                    Utils::Logger::LogInfo("Hot Reload", "Reloaded shader pack 'shaders/shaders.spk'");
                }
            }
        }

        const std::string query = ToLower(state.search);
        const auto matches = [&query](const std::string& text)
        {
            return query.empty() || ToLower(text).find(query) != std::string::npos;
        };

        ImGui::SetNextWindowPos(ImVec2(80.0f, 80.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(880.0f, 560.0f), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Resources"))
        {
            ImGui::End();
            return;
        }

        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.42f);
        ImGui::InputTextWithHint("##resource_search", "Search resources...",
            state.search, IM_ARRAYSIZE(state.search));
        ImGui::SameLine();
        if (ImGui::Button("Clear"))
            state.search[0] = '\0';
        ImGui::SameLine();
        ImGui::TextDisabled("%zu meshes | %zu materials | %zu textures | %zu shader variants | %zu audio clips",
            meshes.size(), materials.size(), textures.size(), shaders.size(), audioClips.size());

        ImGui::Checkbox("Hot reload", &hotReload.enabled);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120.0f);
        ImGui::DragFloat("##hotreload_interval", &hotReload.pollInterval,
            0.05f, 0.05f, 10.0f, "Poll %.2fs");
        ImGui::SameLine();
        if (ImGui::Button("Reload all"))
        {
            hotReload.forceReloadAll = true;
            hotReload.timer = hotReload.pollInterval;
        }
        if (hotReload.reloadCount > 0)
        {
            ImGui::SameLine();
            ImGui::TextDisabled("Reloads: %llu",
                static_cast<unsigned long long>(hotReload.reloadCount));
        }
        if (!hotReload.lastEvent.empty())
            ImGui::TextDisabled("Last: %s", hotReload.lastEvent.c_str());

        constexpr ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders |
            ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_Sortable |
            ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;
        const auto tableHeight = []()
        {
            return std::max(120.0f, ImGui::GetContentRegionAvail().y - 150.0f);
        };
        const auto drawDetailsSeparator = []()
        {
            ImGui::SeparatorText("Details");
        };

        if (ImGui::BeginTabBar("##resource_tabs"))
        {
            if (ImGui::BeginTabItem(("Meshes (" + std::to_string(meshes.size()) + ")").c_str()))
            {
                std::vector<Components::Mesh*> visibleMeshes;
                visibleMeshes.reserve(meshes.size());
                for (Components::Mesh* mesh : meshes)
                {
                    if (!mesh)
                        continue;
                    const std::string haystack = std::to_string(mesh->GetId()) + " " +
                        mesh->GetSourcePath() + " " + FormatAssetId(mesh->GetAssetId());
                    if (matches(haystack))
                        visibleMeshes.push_back(mesh);
                }

                if (ImGui::BeginTable("##resources_meshes", 6, tableFlags,
                        ImVec2(0.0f, tableHeight())))
                {
                    ImGui::TableSetupScrollFreeze(0, 1);
                    ImGui::TableSetupColumn("Id", ImGuiTableColumnFlags_WidthFixed |
                        ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortAscending, 55.0f);
                    ImGui::TableSetupColumn("Source", ImGuiTableColumnFlags_WidthStretch, 2.0f);
                    ImGui::TableSetupColumn("Asset", ImGuiTableColumnFlags_WidthFixed, 190.0f);
                    ImGui::TableSetupColumn("Vertices", ImGuiTableColumnFlags_WidthFixed, 85.0f);
                    ImGui::TableSetupColumn("Indices", ImGuiTableColumnFlags_WidthFixed, 85.0f);
                    ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 90.0f);
                    ImGui::TableHeadersRow();

                    ApplyTableSort(ImGui::TableGetSortSpecs(), visibleMeshes,
                        [](const Components::Mesh* left, const Components::Mesh* right, int column)
                        {
                            switch (column)
                            {
                            case 0: return CompareValues(left->GetId(), right->GetId());
                            case 1: return left->GetSourcePath().compare(right->GetSourcePath());
                            case 2: return CompareValues(left->GetAssetId(), right->GetAssetId());
                            case 3: return CompareValues(left->GetVertexCount(), right->GetVertexCount());
                            case 4: return CompareValues(left->GetIndexCount(), right->GetIndexCount());
                            default: return CompareValues(MeshMemoryBytes(*left), MeshMemoryBytes(*right));
                            }
                        });

                    ImGuiListClipper clipper;
                    clipper.Begin(static_cast<int>(visibleMeshes.size()));
                    while (clipper.Step())
                    {
                        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
                        {
                            Components::Mesh* mesh = visibleMeshes[static_cast<std::size_t>(row)];
                            ImGui::PushID(static_cast<int>(mesh->GetId()));
                            ImGui::TableNextRow();

                            ImGui::TableSetColumnIndex(0);
                            const std::string id = std::to_string(mesh->GetId());
                            if (ImGui::Selectable(id.c_str(), state.selectedMesh == mesh->GetId(),
                                    ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
                                state.selectedMesh = mesh->GetId();

                            ImGui::TableSetColumnIndex(1);
                            ImGui::TextUnformatted(mesh->GetSourcePath().c_str());
                            ImGui::TableSetColumnIndex(2);
                            ImGui::TextUnformatted(FormatAssetId(mesh->GetAssetId()).c_str());
                            ImGui::TableSetColumnIndex(3);
                            ImGui::TextUnformatted(FormatCount(mesh->GetVertexCount()).c_str());
                            ImGui::TableSetColumnIndex(4);
                            ImGui::TextUnformatted(FormatCount(mesh->GetIndexCount()).c_str());
                            ImGui::TableSetColumnIndex(5);
                            ImGui::TextUnformatted(FormatBytes(MeshMemoryBytes(*mesh)).c_str());
                            ImGui::PopID();
                        }
                    }

                    if (visibleMeshes.empty())
                    {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextDisabled("No meshes match the current search.");
                    }

                    ImGui::EndTable();
                }

                drawDetailsSeparator();
                Components::Mesh* selected = state.selectedMesh != 0
                    ? Components::Mesh::FindById(state.selectedMesh)
                    : nullptr;
                if (!selected)
                {
                    ImGui::TextDisabled("Select a mesh to inspect it.");
                }
                else
                {
                    ImGui::Text("Mesh #%u", selected->GetId());
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Reload"))
                    {
                        if (selected->LoadModel(selected->GetSourcePath()))
                        {
                            ++hotReload.reloadCount;
                            hotReload.lastEvent = "Mesh " + selected->GetSourcePath();
                        }
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Copy path"))
                        ImGui::SetClipboardText(selected->GetSourcePath().c_str());
                    ImGui::TextWrapped("Source: %s", selected->GetSourcePath().c_str());
                    ImGui::Text("Asset: %s", FormatAssetId(selected->GetAssetId()).c_str());
                    ImGui::Text("Vertices: %s   Indices: %s   Revision: %llu",
                        FormatCount(selected->GetVertexCount()).c_str(),
                        FormatCount(selected->GetIndexCount()).c_str(),
                        static_cast<unsigned long long>(selected->GetRevision()));
                    ImGui::Text("CPU memory: %s", FormatBytes(MeshMemoryBytes(*selected)).c_str());
                }

                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem(("Materials (" + std::to_string(materials.size()) + ")").c_str()))
            {
                std::vector<Components::Material*> visibleMaterials;
                visibleMaterials.reserve(materials.size());
                for (Components::Material* material : materials)
                {
                    if (!material)
                        continue;
                    const Scene::GameObject* owner = material->GetGameObject();
                    const std::string haystack = std::to_string(material->GetId()) + " " +
                        (owner ? owner->GetName() : std::string("unassigned")) + " " +
                        material->GetTexturePath() + " " +
                        RenderQueueName(material->GetRenderQueue());
                    if (matches(haystack))
                        visibleMaterials.push_back(material);
                }

                if (ImGui::BeginTable("##resources_materials", 6, tableFlags,
                        ImVec2(0.0f, tableHeight())))
                {
                    ImGui::TableSetupScrollFreeze(0, 1);
                    ImGui::TableSetupColumn("Id", ImGuiTableColumnFlags_WidthFixed |
                        ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortAscending, 55.0f);
                    ImGui::TableSetupColumn("Owner", ImGuiTableColumnFlags_WidthStretch, 1.5f);
                    ImGui::TableSetupColumn("Color", ImGuiTableColumnFlags_WidthFixed |
                        ImGuiTableColumnFlags_NoSort, 42.0f);
                    ImGui::TableSetupColumn("Texture", ImGuiTableColumnFlags_WidthStretch, 2.0f);
                    ImGui::TableSetupColumn("Queue", ImGuiTableColumnFlags_WidthFixed, 105.0f);
                    ImGui::TableSetupColumn("Shininess", ImGuiTableColumnFlags_WidthFixed, 80.0f);
                    ImGui::TableHeadersRow();

                    ApplyTableSort(ImGui::TableGetSortSpecs(), visibleMaterials,
                        [](const Components::Material* left, const Components::Material* right, int column)
                        {
                            const Scene::GameObject* leftOwner = left->GetGameObject();
                            const Scene::GameObject* rightOwner = right->GetGameObject();
                            switch (column)
                            {
                            case 0: return CompareValues(left->GetId(), right->GetId());
                            case 1:
                                return (leftOwner ? leftOwner->GetName() : std::string("unassigned"))
                                    .compare(rightOwner ? rightOwner->GetName() : std::string("unassigned"));
                            case 3: return left->GetTexturePath().compare(right->GetTexturePath());
                            case 4: return CompareValues(left->GetRenderQueue(), right->GetRenderQueue());
                            case 5: return CompareValues(left->GetShininess(), right->GetShininess());
                            default: return 0;
                            }
                        });

                    ImGuiListClipper clipper;
                    clipper.Begin(static_cast<int>(visibleMaterials.size()));
                    while (clipper.Step())
                    {
                        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
                        {
                            Components::Material* material =
                                visibleMaterials[static_cast<std::size_t>(row)];
                            const Scene::GameObject* owner = material->GetGameObject();
                            ImGui::PushID(static_cast<int>(material->GetId()));
                            ImGui::TableNextRow();

                            ImGui::TableSetColumnIndex(0);
                            const std::string id = std::to_string(material->GetId());
                            if (ImGui::Selectable(id.c_str(), state.selectedMaterial == material->GetId(),
                                    ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
                                state.selectedMaterial = material->GetId();

                            ImGui::TableSetColumnIndex(1);
                            ImGui::TextUnformatted(owner ? owner->GetName().c_str() : "unassigned");
                            ImGui::TableSetColumnIndex(2);
                            const glm::vec4& color = material->GetColor();
                            ImGui::ColorButton("##swatch", ImVec4(color.r, color.g, color.b, color.a),
                                ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop |
                                ImGuiColorEditFlags_NoPicker | ImGuiColorEditFlags_AlphaPreview,
                                ImVec2(18.0f, 18.0f));
                            ImGui::TableSetColumnIndex(3);
                            ImGui::TextUnformatted(material->GetTexturePath().empty()
                                ? "-"
                                : material->GetTexturePath().c_str());
                            ImGui::TableSetColumnIndex(4);
                            ImGui::TextUnformatted(RenderQueueName(material->GetRenderQueue()).c_str());
                            ImGui::TableSetColumnIndex(5);
                            ImGui::TextUnformatted(FormatFloatValue(material->GetShininess(), 1).c_str());
                            ImGui::PopID();
                        }
                    }

                    if (visibleMaterials.empty())
                    {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextDisabled("No materials match the current search.");
                    }

                    ImGui::EndTable();
                }

                drawDetailsSeparator();
                Components::Material* selected = state.selectedMaterial != 0
                    ? Components::Material::FindById(state.selectedMaterial)
                    : nullptr;
                if (!selected)
                {
                    ImGui::TextDisabled("Select a material to inspect it.");
                }
                else
                {
                    const Scene::GameObject* owner = selected->GetGameObject();
                    const glm::vec4& color = selected->GetColor();
                    const glm::vec3& ambient = selected->GetAmbient();
                    const glm::vec3& specular = selected->GetSpecular();
                    const Utils::ShaderReference& shader = selected->GetShader();

                    ImGui::Text("Material #%u", selected->GetId());
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Reload texture"))
                    {
                        if (m_impl->pipeline && !selected->GetTexturePath().empty() &&
                            m_impl->pipeline->ReloadTexture(selected->GetTexturePath()))
                        {
                            ++hotReload.reloadCount;
                            hotReload.lastEvent = "Texture " + selected->GetTexturePath();
                        }
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Copy texture"))
                        ImGui::SetClipboardText(selected->GetTexturePath().c_str());
                    ImGui::Text("Owner: %s", owner ? owner->GetName().c_str() : "unassigned");
                    ImGui::TextWrapped("Texture: %s",
                        selected->GetTexturePath().empty() ? "-" : selected->GetTexturePath().c_str());
                    ImGui::Text("Queue: %s   Transparent: %s",
                        RenderQueueName(selected->GetRenderQueue()).c_str(),
                        selected->IsTransparent() ? "yes" : "no");
                    ImGui::Text("Color: %.3f %.3f %.3f %.3f", color.r, color.g, color.b, color.a);
                    ImGui::Text("Ambient: %.3f %.3f %.3f   Specular: %.3f %.3f %.3f   Shininess: %.1f",
                        ambient.r, ambient.g, ambient.b,
                        specular.r, specular.g, specular.b, selected->GetShininess());
                    const std::string shaderLabel = shader.IsValid()
                        ? "variant " + FormatVariant(shader.variantHash)
                        : "Default";
                    ImGui::Text("Shader: %s", shaderLabel.c_str());
                }

                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem(("Textures (" + std::to_string(textures.size()) + ")").c_str()))
            {
                std::vector<TextureEntry> visibleTextures;
                visibleTextures.reserve(textures.size());
                for (const TextureEntry& entry : textures)
                {
                    if (matches(entry.path + " " + FormatAssetId(entry.assetId)))
                        visibleTextures.push_back(entry);
                }

                if (ImGui::BeginTable("##resources_textures", 3, tableFlags,
                        ImVec2(0.0f, tableHeight())))
                {
                    ImGui::TableSetupScrollFreeze(0, 1);
                    ImGui::TableSetupColumn("Path", ImGuiTableColumnFlags_WidthStretch |
                        ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortAscending, 2.0f);
                    ImGui::TableSetupColumn("Asset", ImGuiTableColumnFlags_WidthFixed, 190.0f);
                    ImGui::TableSetupColumn("Materials", ImGuiTableColumnFlags_WidthFixed, 90.0f);
                    ImGui::TableHeadersRow();

                    ApplyTableSort(ImGui::TableGetSortSpecs(), visibleTextures,
                        [](const TextureEntry& left, const TextureEntry& right, int column)
                        {
                            switch (column)
                            {
                            case 0: return left.path.compare(right.path);
                            case 1: return CompareValues(left.assetId, right.assetId);
                            default: return CompareValues(left.materialCount, right.materialCount);
                            }
                        });

                    ImGuiListClipper clipper;
                    clipper.Begin(static_cast<int>(visibleTextures.size()));
                    while (clipper.Step())
                    {
                        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
                        {
                            const TextureEntry& entry = visibleTextures[static_cast<std::size_t>(row)];
                            ImGui::PushID(entry.path.c_str());
                            ImGui::TableNextRow();

                            ImGui::TableSetColumnIndex(0);
                            if (ImGui::Selectable(entry.path.c_str(), state.selectedTexture == entry.path,
                                    ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
                                state.selectedTexture = entry.path;
                            ImGui::TableSetColumnIndex(1);
                            ImGui::TextUnformatted(FormatAssetId(entry.assetId).c_str());
                            ImGui::TableSetColumnIndex(2);
                            ImGui::TextUnformatted(FormatCount(entry.materialCount).c_str());
                            ImGui::PopID();
                        }
                    }

                    if (visibleTextures.empty())
                    {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::TextDisabled("No textures match the current search.");
                    }

                    ImGui::EndTable();
                }

                drawDetailsSeparator();
                const auto selected = std::find_if(textures.begin(), textures.end(),
                    [&state](const TextureEntry& entry) { return entry.path == state.selectedTexture; });
                if (selected == textures.end())
                {
                    ImGui::TextDisabled("Select a texture to inspect it.");
                }
                else
                {
                    std::error_code error;
                    const bool exists = std::filesystem::exists(selected->path, error);
                    if (ImGui::SmallButton("Reload"))
                    {
                        if (m_impl->pipeline && m_impl->pipeline->ReloadTexture(selected->path))
                        {
                            ++hotReload.reloadCount;
                            hotReload.lastEvent = "Texture " + selected->path;
                        }
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Copy path"))
                        ImGui::SetClipboardText(selected->path.c_str());
                    ImGui::SameLine();
                    ImGui::Text("Disk: %s", exists ? "found" : "missing");
                    ImGui::TextWrapped("Path: %s", selected->path.c_str());
                    ImGui::Text("Asset: %s   Materials: %s",
                        FormatAssetId(selected->assetId).c_str(),
                        FormatCount(selected->materialCount).c_str());
                }

                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem(("Shaders (" + std::to_string(shaders.size()) + ")").c_str()))
            {
                std::vector<ShaderEntry> visibleShaders;
                visibleShaders.reserve(shaders.size());
                for (const ShaderEntry& entry : shaders)
                {
                    const std::string haystack = entry.pack
                        ? "custom " + std::to_string(entry.variant)
                        : "default";
                    if (matches(haystack))
                        visibleShaders.push_back(entry);
                }

                if (ImGui::BeginTable("##resources_shaders", 4, tableFlags,
                        ImVec2(0.0f, tableHeight())))
                {
                    ImGui::TableSetupScrollFreeze(0, 1);
                    ImGui::TableSetupColumn("Shader", ImGuiTableColumnFlags_WidthStretch |
                        ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortAscending, 2.0f);
                    ImGui::TableSetupColumn("Variant", ImGuiTableColumnFlags_WidthFixed, 120.0f);
                    ImGui::TableSetupColumn("Materials", ImGuiTableColumnFlags_WidthFixed, 90.0f);
                    ImGui::TableSetupColumn("Pack", ImGuiTableColumnFlags_WidthFixed, 180.0f);
                    ImGui::TableHeadersRow();

                    ApplyTableSort(ImGui::TableGetSortSpecs(), visibleShaders,
                        [](const ShaderEntry& left, const ShaderEntry& right, int column)
                        {
                            switch (column)
                            {
                            case 0: return CompareValues(left.key, right.key);
                            case 1: return CompareValues(left.variant, right.variant);
                            case 2: return CompareValues(left.materialCount, right.materialCount);
                            default: return CompareValues(
                                reinterpret_cast<std::uintptr_t>(left.pack),
                                reinterpret_cast<std::uintptr_t>(right.pack));
                            }
                        });

                    ImGuiListClipper clipper;
                    clipper.Begin(static_cast<int>(visibleShaders.size()));
                    while (clipper.Step())
                    {
                        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
                        {
                            const ShaderEntry& entry = visibleShaders[static_cast<std::size_t>(row)];
                            const std::string name = entry.pack ? "Custom shader" : "Default shader";
                            ImGui::PushID(static_cast<int>(entry.key));
                            ImGui::TableNextRow();

                            ImGui::TableSetColumnIndex(0);
                            if (ImGui::Selectable(name.c_str(),
                                    state.shaderSelected && state.selectedShader == entry.key,
                                    ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
                            {
                                state.selectedShader = entry.key;
                                state.shaderSelected = true;
                            }
                            ImGui::TableSetColumnIndex(1);
                            ImGui::TextUnformatted(entry.pack
                                ? FormatVariant(entry.variant).c_str()
                                : "-");
                            ImGui::TableSetColumnIndex(2);
                            ImGui::TextUnformatted(FormatCount(entry.materialCount).c_str());
                            ImGui::TableSetColumnIndex(3);
                            ImGui::Text("%p", static_cast<const void*>(entry.pack));
                            ImGui::PopID();
                        }
                    }

                    if (visibleShaders.empty())
                    {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::TextDisabled("No shader variants match the current search.");
                    }

                    ImGui::EndTable();
                }

                drawDetailsSeparator();
                const auto selected = std::find_if(shaders.begin(), shaders.end(),
                    [&state](const ShaderEntry& entry)
                    {
                        return state.shaderSelected && entry.key == state.selectedShader;
                    });
                if (selected == shaders.end())
                {
                    ImGui::TextDisabled("Select a shader variant to inspect it.");
                }
                else
                {
                    ImGui::Text("Shader: %s", selected->pack ? "Custom shader" : "Default shader");
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Reload pack"))
                    {
                        if (m_impl->pipeline && m_impl->pipeline->ReloadShaderPack())
                        {
                            ++hotReload.reloadCount;
                            hotReload.lastEvent = "Shader pack";
                        }
                    }
                    ImGui::Text("Variant: 0x%08X   Materials: %s",
                        selected->variant, FormatCount(selected->materialCount).c_str());
                    ImGui::Text("Pack: %p", static_cast<const void*>(selected->pack));
                }

                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem(("Audio (" + std::to_string(audioClips.size()) + ")").c_str()))
            {
                std::vector<std::shared_ptr<const Audio::AudioClip>> visibleClips;
                visibleClips.reserve(audioClips.size());
                for (const std::shared_ptr<const Audio::AudioClip>& clip : audioClips)
                {
                    if (!clip)
                        continue;
                    if (matches(clip->sourcePath + " " + FormatAssetId(clip->assetId)))
                        visibleClips.push_back(clip);
                }

                if (ImGui::BeginTable("##resources_audio", 6, tableFlags,
                        ImVec2(0.0f, tableHeight())))
                {
                    ImGui::TableSetupScrollFreeze(0, 1);
                    ImGui::TableSetupColumn("Path", ImGuiTableColumnFlags_WidthStretch |
                        ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortAscending, 2.0f);
                    ImGui::TableSetupColumn("Asset", ImGuiTableColumnFlags_WidthFixed, 190.0f);
                    ImGui::TableSetupColumn("Rate", ImGuiTableColumnFlags_WidthFixed, 80.0f);
                    ImGui::TableSetupColumn("Channels", ImGuiTableColumnFlags_WidthFixed, 75.0f);
                    ImGui::TableSetupColumn("Duration", ImGuiTableColumnFlags_WidthFixed, 90.0f);
                    ImGui::TableSetupColumn("PCM", ImGuiTableColumnFlags_WidthFixed, 90.0f);
                    ImGui::TableHeadersRow();

                    ApplyTableSort(ImGui::TableGetSortSpecs(), visibleClips,
                        [](const std::shared_ptr<const Audio::AudioClip>& left,
                           const std::shared_ptr<const Audio::AudioClip>& right, int column)
                        {
                            switch (column)
                            {
                            case 0: return left->sourcePath.compare(right->sourcePath);
                            case 1: return CompareValues(left->assetId, right->assetId);
                            case 2: return CompareValues(left->sampleRate, right->sampleRate);
                            case 3: return CompareValues(left->channels, right->channels);
                            case 4: return CompareValues(left->GetDuration(), right->GetDuration());
                            default: return CompareValues(left->GetPcmByteSize(), right->GetPcmByteSize());
                            }
                        });

                    ImGuiListClipper clipper;
                    clipper.Begin(static_cast<int>(visibleClips.size()));
                    while (clipper.Step())
                    {
                        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
                        {
                            const std::shared_ptr<const Audio::AudioClip>& clip =
                                visibleClips[static_cast<std::size_t>(row)];
                            ImGui::PushID(clip->sourcePath.c_str());
                            ImGui::TableNextRow();

                            ImGui::TableSetColumnIndex(0);
                            if (ImGui::Selectable(clip->sourcePath.c_str(),
                                    state.selectedAudioClip == clip->assetId,
                                    ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
                                state.selectedAudioClip = clip->assetId;
                            ImGui::TableSetColumnIndex(1);
                            ImGui::TextUnformatted(FormatAssetId(clip->assetId).c_str());
                            ImGui::TableSetColumnIndex(2);
                            ImGui::Text("%u Hz", clip->sampleRate);
                            ImGui::TableSetColumnIndex(3);
                            ImGui::TextUnformatted(FormatCount(clip->channels).c_str());
                            ImGui::TableSetColumnIndex(4);
                            ImGui::TextUnformatted(FormatFloatValue(clip->GetDuration(), 2).c_str());
                            ImGui::TableSetColumnIndex(5);
                            ImGui::TextUnformatted(FormatBytes(clip->GetPcmByteSize()).c_str());
                            ImGui::PopID();
                        }
                    }

                    if (visibleClips.empty())
                    {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::TextDisabled("No audio clips match the current search.");
                    }

                    ImGui::EndTable();
                }

                drawDetailsSeparator();
                const auto selected = std::find_if(audioClips.begin(), audioClips.end(),
                    [&state](const std::shared_ptr<const Audio::AudioClip>& clip)
                    {
                        return clip && clip->assetId == state.selectedAudioClip;
                    });
                if (selected == audioClips.end())
                {
                    ImGui::TextDisabled("Select an audio clip to inspect it.");
                }
                else
                {
                    const Audio::AudioClip& clip = **selected;
                    std::error_code error;
                    const bool exists = std::filesystem::exists(clip.sourcePath, error);
                    if (ImGui::SmallButton("Reload"))
                    {
                        if (Utils::ResourceManager::ReloadAudioClip(clip.sourcePath))
                        {
                            ++hotReload.reloadCount;
                            hotReload.lastEvent = "Audio clip " + clip.sourcePath;
                        }
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Copy path"))
                        ImGui::SetClipboardText(clip.sourcePath.c_str());
                    ImGui::SameLine();
                    ImGui::Text("Disk: %s", exists ? "found" : "missing");
                    ImGui::TextWrapped("Path: %s", clip.sourcePath.c_str());
                    ImGui::Text("Asset: %s", FormatAssetId(clip.assetId).c_str());
                    ImGui::Text("Format: %u Hz, %u channel(s), %s frames",
                        clip.sampleRate, clip.channels,
                        FormatCount(clip.GetFrameCount()).c_str());
                    ImGui::Text("Duration: %s s   PCM: %s",
                        FormatFloatValue(clip.GetDuration(), 3).c_str(),
                        FormatBytes(clip.GetPcmByteSize()).c_str());
                }

                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::End();
    }

    void Debug::DrawLogger()
    {
        if (!m_impl->initialized || !m_impl->context || !m_impl->visible)
            return;
        ImGui::SetCurrentContext(m_impl->context);

        auto& logger = m_impl->logger;
        const std::uint64_t version = Utils::Logger::GetEntryVersion();
        if (logger.version != version)
        {
            logger.entries = Utils::Logger::GetEntrySnapshot();
            logger.version = version;
            logger.senders.clear();
            for (const Utils::LogEntry& entry : logger.entries)
            {
                if (std::find(logger.senders.begin(), logger.senders.end(), entry.sender) == logger.senders.end())
                    logger.senders.push_back(entry.sender);
            }
            std::sort(logger.senders.begin(), logger.senders.end());
            if (!logger.sender.empty() &&
                std::find(logger.senders.begin(), logger.senders.end(), logger.sender) == logger.senders.end())
                logger.sender.clear();
        }

        ImGui::SetNextWindowPos(ImVec2(430.0f, 350.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(900.0f, 380.0f), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Logger"))
        {
            ImGui::End();
            return;
        }

        bool copyRequested = false;
        if (ImGui::Button("Clear"))
        {
            Utils::Logger::ClearEntries();
            logger.entries.clear();
            logger.senders.clear();
            logger.sender.clear();
            logger.version = Utils::Logger::GetEntryVersion();
        }
        ImGui::SameLine();
        if (ImGui::Button("Copy"))
            copyRequested = true;
        ImGui::SameLine();
        if (ImGui::Button("Reset filters"))
        {
            logger.search[0] = '\0';
            logger.sender.clear();
            logger.showInfo = true;
            logger.showWarning = true;
            logger.showError = true;
            logger.showCritical = true;
        }
        ImGui::SameLine();
        ImGui::Checkbox("Auto-scroll", &logger.autoScroll);
        ImGui::SameLine();
        ImGui::TextDisabled("%zu entries", logger.entries.size());

        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
            ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F))
            ImGui::SetKeyboardFocusHere();

        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.42f);
        ImGui::InputTextWithHint("##search", "Search logs...", logger.search, IM_ARRAYSIZE(logger.search));
        ImGui::SameLine();

        ImGui::SetNextItemWidth(180.0f);
        if (ImGui::BeginCombo("##source", logger.sender.empty() ? "All sources" : logger.sender.c_str()))
        {
            if (ImGui::Selectable("All sources", logger.sender.empty()))
                logger.sender.clear();
            for (const std::string& sender : logger.senders)
            {
                const bool selected = sender == logger.sender;
                if (ImGui::Selectable(sender.c_str(), selected))
                    logger.sender = sender;
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        ImGui::SameLine();
        ImGui::Checkbox("Info", &logger.showInfo);
        ImGui::SameLine();
        ImGui::Checkbox("Warning", &logger.showWarning);
        ImGui::SameLine();
        ImGui::Checkbox("Error", &logger.showError);
        ImGui::SameLine();
        ImGui::Checkbox("Critical", &logger.showCritical);

        const std::string loweredQuery = ToLower(logger.search);
        std::vector<size_t> visible;
        visible.reserve(logger.entries.size());
        for (size_t index = 0; index < logger.entries.size(); ++index)
        {
            const Utils::LogEntry& entry = logger.entries[index];
            if ((entry.level == "INFO" && !logger.showInfo) ||
                (entry.level == "WARNING" && !logger.showWarning) ||
                (entry.level == "ERROR" && !logger.showError) ||
                (entry.level == "CRITICAL ERROR" && !logger.showCritical))
                continue;
            if (!logger.sender.empty() && entry.sender != logger.sender)
                continue;
            if (!loweredQuery.empty() &&
                ToLower(entry.level + '\n' + entry.sender + '\n' + entry.message + '\n' + entry.timestamp)
                        .find(loweredQuery) == std::string::npos)
                continue;

            visible.push_back(index);
        }

        const float statusHeight = ImGui::GetTextLineHeightWithSpacing();
        const float tableHeight = std::max(60.0f, ImGui::GetContentRegionAvail().y - statusHeight);
        constexpr ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders |
            ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_Sortable |
            ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;

        if (ImGui::BeginTable("##logs", 4, tableFlags, ImVec2(0.0f, tableHeight)))
        {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed |
                ImGuiTableColumnFlags_DefaultSort, 145.0f);
            ImGui::TableSetupColumn("Level", ImGuiTableColumnFlags_WidthFixed, 105.0f);
            ImGui::TableSetupColumn("Source", ImGuiTableColumnFlags_WidthFixed, 135.0f);
            ImGui::TableSetupColumn("Message", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableHeadersRow();

            if (ImGuiTableSortSpecs* sortSpecs = ImGui::TableGetSortSpecs();
                sortSpecs && sortSpecs->SpecsCount > 0)
            {
                std::stable_sort(visible.begin(), visible.end(),
                    [&](size_t leftIndex, size_t rightIndex)
                    {
                        const Utils::LogEntry& left = logger.entries[leftIndex];
                        const Utils::LogEntry& right = logger.entries[rightIndex];
                        for (int specIndex = 0; specIndex < sortSpecs->SpecsCount; ++specIndex)
                        {
                            const ImGuiTableColumnSortSpecs& spec = sortSpecs->Specs[specIndex];
                            int comparison = 0;
                            switch (spec.ColumnIndex)
                            {
                            case 0:
                                comparison = left.timestamp.compare(right.timestamp);
                                break;
                            case 1:
                                comparison = LogLevelRank(left.level) - LogLevelRank(right.level);
                                if (comparison == 0)
                                    comparison = left.level.compare(right.level);
                                break;
                            case 2:
                                comparison = left.sender.compare(right.sender);
                                break;
                            default:
                                comparison = left.message.compare(right.message);
                                break;
                            }
                            if (comparison == 0)
                                continue;
                            return spec.SortDirection == ImGuiSortDirection_Descending
                                ? comparison > 0
                                : comparison < 0;
                        }
                        return leftIndex < rightIndex;
                    });
            }

            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(visible.size()));
            while (clipper.Step())
            {
                for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
                {
                    const Utils::LogEntry& entry = logger.entries[visible[static_cast<size_t>(row)]];
                    ImGui::PushID(static_cast<int>(visible[static_cast<size_t>(row)]));
                    ImGui::TableNextRow();
                    if (entry.level == "ERROR" || entry.level == "CRITICAL ERROR")
                        ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(120, 28, 28, 60));

                    ImGui::TableSetColumnIndex(0);
                    DrawLoggerText(entry.timestamp, loweredQuery);

                    ImGui::TableSetColumnIndex(1);
                    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(LogLevelColor(entry.level)));
                    DrawLoggerText(entry.level, loweredQuery);
                    ImGui::PopStyleColor();

                    ImGui::TableSetColumnIndex(2);
                    DrawLoggerText(entry.sender, loweredQuery);

                    ImGui::TableSetColumnIndex(3);
                    const std::string message = ToSingleLine(entry.message);
                    DrawLoggerText(message, loweredQuery);
                    if (ImGui::IsItemHovered() &&
                        (entry.message.size() > 120 || entry.message.find('\n') != std::string::npos))
                        ImGui::SetTooltip("%s", entry.message.c_str());
                    if (ImGui::BeginPopupContextItem("##log"))
                    {
                        if (ImGui::MenuItem("Copy message"))
                            ImGui::SetClipboardText(entry.message.c_str());
                        if (ImGui::MenuItem("Copy row"))
                        {
                            const std::string line = "[" + entry.timestamp + "] [" + entry.level +
                                "] [" + entry.sender + "]: " + entry.message;
                            ImGui::SetClipboardText(line.c_str());
                        }
                        if (ImGui::MenuItem("Filter by source"))
                            logger.sender = entry.sender;
                        ImGui::EndPopup();
                    }
                    ImGui::PopID();
                }
            }

            if (visible.empty())
            {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(3);
                ImGui::TextDisabled("No log entries match the current filters.");
            }

            if (logger.autoScroll)
                ImGui::SetScrollHereY(1.0f);
            ImGui::EndTable();
        }

        if (copyRequested)
        {
            std::string text;
            for (size_t index : visible)
            {
                const Utils::LogEntry& entry = logger.entries[index];
                text += "[" + entry.timestamp + "] [" + entry.level + "] [" + entry.sender + "]: " +
                    entry.message + "\n";
            }
            ImGui::SetClipboardText(text.c_str());
        }

        ImGui::TextDisabled("%zu of %zu entries", visible.size(), logger.entries.size());
        ImGui::End();
    }

    std::optional<Debug::TextureView> Debug::GetTexture(RenderTarget& target)
    {
        if (!m_impl->initialized || !m_impl->context)
            return std::nullopt;

        ImGui::SetCurrentContext(m_impl->context);

        if (m_impl->api == GraphicsAPI::OpenGL)
        {
            const std::uint64_t texture = target.GetTextureHandle();
            if (texture == 0)
                return std::nullopt;

            return TextureView{ texture, true };
        }

#ifdef SINGULARITY_ENABLE_VULKAN
        if (m_impl->api == GraphicsAPI::Vulkan)
        {
            if (target.GetVulkanColorLayout() !=
                static_cast<std::uint64_t>(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL))
            {
                return std::nullopt;
            }

            const RenderTargetVulkanHandles handles = target.GetVulkanHandles();
            if (!handles.colorImageView)
                return std::nullopt;

            Impl::TargetTexture& texture = m_impl->targetTextures[&target];
            if (texture.imageView != handles.colorImageView)
            {
                if (texture.descriptorSet != 0)
                {
                    if (m_impl->pipeline)
                        m_impl->pipeline->WaitDebugIdle();

                    ImGui_ImplVulkan_RemoveTexture(
                        reinterpret_cast<VkDescriptorSet>(texture.descriptorSet));
                }

                texture.imageView = handles.colorImageView;
                texture.descriptorSet = reinterpret_cast<std::uint64_t>(
                    ImGui_ImplVulkan_AddTexture(
                        reinterpret_cast<VkImageView>(handles.colorImageView),
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
            }

            if (texture.descriptorSet == 0)
                return std::nullopt;

            return TextureView{ texture.descriptorSet, false };
        }
#endif

        return std::nullopt;
    }

#ifdef SINGULARITY_ENABLE_OPENGL
    void Debug::RenderOpenGL()
    {
        if (!m_impl->initialized || !m_impl->context || m_impl->api != GraphicsAPI::OpenGL)
            return;

        ImGui::SetCurrentContext(m_impl->context);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }
#endif

#ifdef SINGULARITY_ENABLE_VULKAN
    void Debug::RenderVulkan(VkCommandBuffer commandBuffer)
    {
        if (!m_impl->initialized || !m_impl->context || m_impl->api != GraphicsAPI::Vulkan)
            return;

        ImGui::SetCurrentContext(m_impl->context);
        ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), commandBuffer);
    }
#endif
}
#endif
