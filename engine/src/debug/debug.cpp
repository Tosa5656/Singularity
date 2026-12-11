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
#include "singularity/graphics/window.h"
#include "singularity/components/component.h"
#include "singularity/components/mesh.h"
#include "singularity/scene/scene.h"
#include "singularity/reflection/registration.h"
#include "singularity/utils/logger.h"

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

        ImGuiContext* context = nullptr;
        Window* window = nullptr;
        RenderPipeline* pipeline = nullptr;
        RenderTarget* renderTarget = nullptr;
        UiCallback uiCallback;
        AssetProvider assetProvider;
        std::unordered_map<ImGuiID, ImGuiTextFilter> propertyFilters;
        LoggerState logger;
        PerformanceState performance;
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