#include "singularity/debug/debug.h"
#include "property_editor.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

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
    }

    struct Debug::Impl
    {
        struct TargetTexture
        {
            void* imageView = nullptr;
            std::uint64_t descriptorSet = 0;
        };

        ImGuiContext* context = nullptr;
        Window* window = nullptr;
        RenderPipeline* pipeline = nullptr;
        RenderTarget* renderTarget = nullptr;
        UiCallback uiCallback;
        AssetProvider assetProvider;
        std::unordered_map<ImGuiID, ImGuiTextFilter> propertyFilters;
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