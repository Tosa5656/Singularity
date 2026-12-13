#include <singularity/singularity.h>
#include <singularity/utils/logger.h>

#ifdef SINGULARITY_ENABLE_DEBUG
#include <imgui.h>
#endif

#include <cmath>
#include <exception>
#include <filesystem>
#include <optional>
#include <vector>

#include <app.h>
#include <rotator.h>
#include <audio_mover.h>
#include <target_resizer.h>

using namespace Singularity;
using namespace Singularity::Scene;
using namespace Singularity::Components;
using namespace Singularity::Input;

SINGULARITY_REGISTER_COMPONENT(Rotator, Singularity::Components::Component, Singularity::Reflection::TypeFlags::None)
{
    using namespace Singularity::Reflection;

    SINGULARITY_PROPERTY(Rotator, m_degreesPerSecond, "degreesPerSecond", Float,
        DisplayName("Degrees Per Second"));
}

SINGULARITY_REGISTER_COMPONENT(AudioMover, Singularity::Components::Component, Singularity::Reflection::TypeFlags::None)
{
    using namespace Singularity::Reflection;

    SINGULARITY_PROPERTY(AudioMover, m_speed, "speed", Float,
        DisplayName("Speed"), Range(0.05, 5.0, 0.05));
    SINGULARITY_PROPERTY(AudioMover, m_nearZ, "nearZ", Float,
        DisplayName("Near Z"), Range(0.0, 20.0, 0.1));
    SINGULARITY_PROPERTY(AudioMover, m_farZ, "farZ", Float,
        DisplayName("Far Z"), Range(0.0, 20.0, 0.1));
}

#ifdef SINGULARITY_ENABLE_DEBUG
static void DrawRenderTargetUi(Debug& debug)
{
    Window* window = debug.GetWindow();

    Singularity::Scene::Scene* scene = window->GetScene();

    ImGui::SetNextWindowSize(ImVec2(440.0f, 320.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Render Target"))
    {
        ImGui::End();
        return;
    }

    RenderTarget* target = debug.GetRenderTarget();
    if (!target || target->GetWidth() == 0 || target->GetHeight() == 0)
    {
        ImGui::TextUnformatted("No render target attached.");
        ImGui::End();
        return;
    }

    ImGui::Text("%ux%u", target->GetWidth(), target->GetHeight());
    ImGui::TextDisabled("F1 - toggle debug UI");

    const std::optional<Debug::TextureView> texture = debug.GetTexture(*target);
    if (!texture)
    {
        ImGui::TextUnformatted("Texture is not ready yet.");
        ImGui::End();
        return;
    }

    const float width = ImGui::GetContentRegionAvail().x;
    const float height = width * static_cast<float>(target->GetHeight()) / static_cast<float>(target->GetWidth());
    const ImVec2 uv0 = texture->flipVertically ? ImVec2(0.0f, 1.0f) : ImVec2(0.0f, 0.0f);
    const ImVec2 uv1 = texture->flipVertically ? ImVec2(1.0f, 0.0f) : ImVec2(1.0f, 1.0f);
    ImGui::Image(static_cast<ImTextureID>(texture->id), ImVec2(width, height), uv0, uv1);

    ImGui::End();

    ImGui::SetNextWindowSize(ImVec2(440.0f, 320.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Components"))
    {
        ImGui::End();
        return;
    }

    std::function<void(GameObject&)> drawObject = [&](GameObject& gameObject)
    {
        if (gameObject.IsDestroyed())
            return;
        ImGui::PushID(&gameObject);
        if (ImGui::TreeNodeEx(gameObject.GetName().c_str(), ImGuiTreeNodeFlags_DefaultOpen))
        {
            for (const auto& component : gameObject.GetComponents())
            {
                debug.Draw(*component);
            }
            const auto children = gameObject.GetChildren();
            for (GameObject* child : children)
                drawObject(*child);
            ImGui::TreePop();
        }
        ImGui::PopID();
    };
    for (GameObject* root : scene->GetRootGameObjects())
        drawObject(*root);

    ImGui::End();

    debug.DrawSceneHierarchy(*scene);
    debug.DrawPerformance();
    debug.DrawResourceBrowser();
    debug.DrawLogger();
}
#endif

static int RunApplication()
{
    ApplicationProperties applicationProperties;
    applicationProperties.title = "Example Game";
    applicationProperties.version = Version(0, 3, 4);

    LoggerSetupInfo loggerSetupInfo;
    loggerSetupInfo.applicationName = "Example Game";
    loggerSetupInfo.useConsoleWrite = true;
    loggerSetupInfo.useFileWrite = true;
    loggerSetupInfo.useMessageBoxes = false;

    Application application(applicationProperties, loggerSetupInfo);

    RenderTargetCreateInfo openGlTargetInfo;
    openGlTargetInfo.width = 1280;
    openGlTargetInfo.height = 720;
    openGlTargetInfo.colorFormat = TextureFormat::eR8G8B8A8Srgb;
    openGlTargetInfo.depth = true;
    openGlTargetInfo.debugName = "Example OpenGL Target";
    RenderTarget openGlRenderTarget(openGlTargetInfo);

    RenderTargetCreateInfo vulkanTargetInfo;
    vulkanTargetInfo.width = 1280;
    vulkanTargetInfo.height = 720;
    vulkanTargetInfo.colorFormat = TextureFormat::eR8G8B8A8Srgb;
    vulkanTargetInfo.depth = true;
    vulkanTargetInfo.debugName = "Example Vulkan Target";
    RenderTarget vulkanRenderTarget(vulkanTargetInfo);

    WindowProperties properties;
    properties.title = "Example Game | OpenGL";
    properties.width = 1280;
    properties.height = 720;
    properties.api = GraphicsAPI::OpenGL;
    properties.resizable = true;
    properties.high_dpi = true;

    WindowProperties properties2;
    properties2.title = "Example Game 2 | Vulkan";
    properties2.width = 1280;
    properties2.height = 720;
    properties2.api = GraphicsAPI::Vulkan;
    properties2.resizable = true;
    properties2.high_dpi = true;

    Window* window = application.CreateWindow(properties);
    Window* window2 = application.CreateWindow(properties2);

    window->SetRenderTarget(&openGlRenderTarget);
    window2->SetRenderTarget(&vulkanRenderTarget);

#ifdef SINGULARITY_ENABLE_DEBUG
    Debug openGlDebug;
    Debug vulkanDebug;

    const Result<void> openGlDebugInit = openGlDebug.Init(*window);
    if (openGlDebugInit)
    {
        openGlDebug.SetUiCallback(DrawRenderTargetUi);
        Utils::Logger::LogInfo("ImGui", "OpenGL layout: " + openGlDebug.GetLayoutPath());
    }
    else
        Utils::Logger::LogError("ImGui", openGlDebugInit.GetError().GetMessage(), Utils::LoggerErrorType::NonCritical);

    const Result<void> vulkanDebugInit = vulkanDebug.Init(*window2);
    if (vulkanDebugInit)
    {
        vulkanDebug.SetUiCallback(DrawRenderTargetUi);
        Utils::Logger::LogInfo("ImGui", "Vulkan layout: " + vulkanDebug.GetLayoutPath());
    }
    else
        Utils::Logger::LogError("ImGui", vulkanDebugInit.GetError().GetMessage(), Utils::LoggerErrorType::NonCritical);
#endif

    Utils::Logger::LogInfo(
        "Example",
        "render targets attached: OpenGL " + std::to_string(openGlRenderTarget.GetWidth()) + "x" +
            std::to_string(openGlRenderTarget.GetHeight()) + ", Vulkan " +
            std::to_string(vulkanRenderTarget.GetWidth()) + "x" + std::to_string(vulkanRenderTarget.GetHeight()));

    Singularity::Scene::Scene scene("Example Scene");
    const std::string scenePath = "scene.scene";
    bool loadedFromFile = false;

    std::error_code fileError;
    if (std::filesystem::exists(scenePath, fileError))
    {
        const Result<void> loadResult =
            Serialization::SceneSerializer::LoadFromFile(scenePath, scene);
        if (loadResult)
        {
            loadedFromFile = true;
        }
        else
        {
            Utils::Logger::LogError("Serialization",
                loadResult.GetError().GetMessage(), Utils::LoggerErrorType::NonCritical);
        }
    }

    if (!loadedFromFile)
    {
        GameObject* cameras = scene.CreateGameObject("Cameras");
        GameObject* lights = scene.CreateGameObject("Lights");
        GameObject* geometry = scene.CreateGameObject("Geometry");
        GameObject* cameraObject = scene.CreateGameObject("Camera", cameras);
        cameraObject->GetTransform()->SetLocalPosition(glm::vec3(0.0f, 2.0f, 7.0f));
        Camera* camera = cameraObject->AddComponent<Camera>();
        camera->SetLookAt(glm::vec3(0.0f, 1.0f, 0.0f));

        GameObject* cameraBObject = scene.CreateGameObject("Camera B", cameras);
        cameraBObject->GetTransform()->SetLocalPosition(glm::vec3(0.0f, 2.0f, -7.0f));
        Camera* cameraB = cameraBObject->AddComponent<Camera>();
        cameraB->SetLookAt(glm::vec3(0.0f, 1.0f, 0.0f));

        GameObject* sunObject = scene.CreateGameObject("Sun", lights);
        sunObject->GetTransform()->SetLocalRotationEuler(glm::vec3(-55.0f, -35.0f, 0.0f));
        Light* sun = sunObject->AddComponent<Light>();
        sun->SetType(LightType::Directional);
        sun->SetColor(glm::vec3(1.0f, 0.96f, 0.9f));
        sun->SetIntensity(1.1f);
        sun->SetAmbient(glm::vec3(0.12f));

        GameObject* lampObject = scene.CreateGameObject("Lamp", lights);
        lampObject->GetTransform()->SetLocalPosition(glm::vec3(3.5f, 3.0f, 2.0f));
        Light* lamp = lampObject->AddComponent<Light>();
        lamp->SetType(Singularity::LightType::Point);
        lamp->SetColor(glm::vec3(1.0f, 0.55f, 0.25f));
        lamp->SetIntensity(4.0f);
        lamp->SetAttenuation(glm::vec3(1.0f, 0.22f, 0.2f));

        GameObject* meshLibrary = scene.CreateGameObject("Mesh Library");
        Mesh* cubeMesh = meshLibrary->AddComponent<Mesh>();
        if (!cubeMesh->LoadModel("assets/cube.obj"))
        {
            Utils::Logger::LogError("Example", "Failed to load assets/cube.obj", Utils::LoggerErrorType::NonCritical);
            return 1;
        }

        Mesh* planeMesh = meshLibrary->AddComponent<Mesh>();
        if (!planeMesh->LoadModel("assets/plane.obj"))
        {
            Utils::Logger::LogError("Example", "Failed to load assets/plane.obj", Utils::LoggerErrorType::NonCritical);
            return 1;
        }

        GameObject* ground = scene.CreateGameObject("Ground", geometry);
        ground->GetTransform()->SetLocalPosition(glm::vec3(0.0f, 0.0f, 0.0f));
        MeshRenderer* groundRenderer = ground->AddComponent<MeshRenderer>();
        groundRenderer->SetMesh(planeMesh);
        Material* groundMaterial = ground->AddComponent<Material>();
        groundMaterial->SetColor(glm::vec4(0.55f, 0.58f, 0.62f, 1.0f));
        groundMaterial->SetAmbient(glm::vec3(0.6f));
        groundMaterial->SetSpecular(glm::vec3(0.15f));
        groundMaterial->SetShininess(16.0f);

        const glm::vec4 colors[] = {
            glm::vec4(0.95f, 0.35f, 0.3f, 0.5f),
            glm::vec4(0.35f, 0.75f, 0.4f, 0.75f),
            glm::vec4(0.35f, 0.55f, 0.95f, 1.0f)
        };
        const glm::vec3 positions[] = {
            glm::vec3(-3.5f, 1.0f, 0.0f),
            glm::vec3(0.0f, 1.0f, 0.0f),
            glm::vec3(3.5f, 1.0f, 0.0f)
        };

        for (int index = 0; index < 3; ++index)
        {
            GameObject* cube = scene.CreateGameObject("Cube", geometry);
            cube->GetTransform()->SetLocalPosition(positions[index]);
            MeshRenderer* renderer = cube->AddComponent<MeshRenderer>();
            renderer->SetMesh(cubeMesh);
            cube->AddComponent<Rotator>(6.0f + static_cast<float>(index) * 12.0f);

            Material* material = cube->AddComponent<Material>();
            material->SetColor(colors[index]);
            material->SetTexturePath("assets/texture.png");
            material->SetAmbient(glm::vec3(0.9f));
            material->SetSpecular(glm::vec3(0.65f));
            material->SetShininess(64.0f);
            material->SetRenderQueue(RenderQueue::Transparent);
        }

        const Result<void> saveResult = Serialization::SceneSerializer::SaveToFile(scene, scenePath);
        if (!saveResult)
        {
            Utils::Logger::LogError("Serialization",
                saveResult.GetError().GetMessage(), Utils::LoggerErrorType::NonCritical);
        }
    }

    GameObject* appObject = scene.GetGameObject("Application");
    if (!appObject)
        appObject = scene.CreateGameObject("Application");
    if (!appObject->GetComponent<AppController>())
        appObject->AddComponent<AppController>(application, *window2);

    GameObject* resizerObject = scene.GetGameObject("Render Target Resizer");
    if (!resizerObject)
        resizerObject = scene.CreateGameObject("Render Target Resizer");
    if (!resizerObject->GetComponent<TargetResizer>())
        resizerObject->AddComponent<TargetResizer>(&openGlRenderTarget, &vulkanRenderTarget);

    GameObject* cameraObject = scene.GetGameObject("Camera");
    Camera* cameraA = cameraObject ? cameraObject->GetComponent<Camera>() : nullptr;
    GameObject* cameraBObject = scene.GetGameObject("Camera B");
    Camera* cameraB = cameraBObject ? cameraBObject->GetComponent<Camera>() : nullptr;

    if (cameraA)
        window->SetCamera(cameraA);
    if (cameraB)
        window2->SetCamera(cameraB);

    GameObject* groundObject = scene.GetGameObject("Ground");
    MeshRenderer* groundRenderer = groundObject ? groundObject->GetComponent<MeshRenderer>() : nullptr;
    Material* groundMaterial = groundObject ? groundObject->GetComponent<Material>() : nullptr;
    Mesh* cubeMesh = Mesh::FindByAssetId(HashAssetPath("assets/cube.obj"));
    Mesh* planeMesh = Mesh::FindByAssetId(HashAssetPath("assets/plane.obj"));

    const bool sceneValid = cameraA && cameraB && groundRenderer && groundMaterial &&
        cubeMesh && planeMesh &&
        groundRenderer->GetMesh() == planeMesh &&
        groundMaterial->GetTexturePath().empty();

    if (cameraObject && !cameraObject->GetComponent<AudioListener>())
        cameraObject->AddComponent<AudioListener>();

    if (cubeMesh)
    {
        GameObject* audioCube = scene.GetGameObject("Audio Cube");
        if (!audioCube)
        {
            audioCube = scene.CreateGameObject("Audio Cube", scene.GetGameObject("Geometry"));
            audioCube->GetTransform()->SetLocalPosition(glm::vec3(0.0f, 1.5f, 3.0f));
        }

        if (!audioCube->GetComponent<MeshRenderer>())
        {
            MeshRenderer* renderer = audioCube->AddComponent<MeshRenderer>();
            renderer->SetMesh(cubeMesh);

            Material* material = audioCube->AddComponent<Material>();
            material->SetColor(glm::vec4(1.0f, 0.55f, 0.15f, 1.0f));
            material->SetTexturePath("assets/texture.png");
            material->SetAmbient(glm::vec3(0.9f));
            material->SetSpecular(glm::vec3(0.7f));
            material->SetShininess(64.0f);
        }

        if (!audioCube->GetComponent<AudioMover>())
            audioCube->AddComponent<AudioMover>(0.7f, 1.5f, 5.5f);

        if (!audioCube->GetComponent<Rotator>())
            audioCube->AddComponent<Rotator>(18.0f);

        if (!audioCube->GetComponent<AudioSource>())
        {
            AudioSource* source = audioCube->AddComponent<AudioSource>();
            source->SetClipPath("assets/test.wav");
            source->SetLoop(true);
            source->SetPlayOnAwake(true);
            source->SetSpatial(true);
            source->SetGain(0.8f);
            source->SetMinDistance(1.0f);
            source->SetMaxDistance(12.0f);
            source->SetRolloffFactor(1.0f);
        }

        Utils::Logger::LogInfo("Example", "audio demo: Audio Cube plays assets/test.wav while moving toward and away from Camera");
    }
    else
    {
        Utils::Logger::LogWarning("Example", "audio demo skipped: assets/cube.obj is not loaded");
    }

    Utils::Logger::LogInfo("Serialization",
        std::string("scene.scene ") + (loadedFromFile ? "loaded" : "created") +
        ", valid: " + (sceneValid ? "yes" : "no") +
        ", objects: " + std::to_string(scene.GetGameObjectCount()) +
        ", formatVersion: " + std::to_string(Serialization::SceneSerializer::kFormatVersion));

    Reflection::TypeRegistry::Get().Dump();

    if (cameraA)
    {
        Utils::Logger::LogInfo("Example",
            std::string("camera GetTypeId() matches static kTypeId: ") +
                (cameraA->GetTypeId() == Camera::kTypeId ? "yes" : "no"));

        if (const Reflection::TypeInfo* cameraInfo = Reflection::TypeRegistry::Get().Find(Camera::kTypeId))
        {
            if (const Reflection::Property* fovProperty = cameraInfo->FindProperty("fov"))
            {
                Reflection::Set(cameraA, *fovProperty, 60.0f);
                Utils::Logger::LogInfo("Example",
                    "camera fov via reflection: " + std::to_string(cameraA->GetFov()));
            }

            if (const Reflection::Property* enabledProperty = cameraInfo->FindProperty("enabled"))
            {
                Utils::Logger::LogInfo("Example",
                    std::string("inherited property resolved: ") + enabledProperty->name);
            }
        }
    }

    GameObject* helperObject = scene.CreateGameObject("Reflection Helper");
    Components::Component* created = helperObject->CreateComponent(MeshRenderer::kTypeId);
    Utils::Logger::LogInfo("Example",
        created ? "created MeshRenderer by TypeId" : "CreateComponent failed");

    if (cameraObject)
    {
        Utils::Logger::LogInfo("Example",
            "camera object id: " + std::to_string(cameraObject->GetId()));
        Utils::Logger::LogInfo("Example",
            std::string("GetGameObjectById resolves camera: ") +
                (scene.GetGameObjectById(cameraObject->GetId()) == cameraObject ? "yes" : "no"));
    }

    GameObject* restoredObject = scene.CreateGameObject(987654321, "Restored Object");
    Utils::Logger::LogInfo("Example",
        "restored object id: " + std::to_string(restoredObject->GetId()) +
            ", lookup: " +
            (scene.GetGameObjectById(987654321) == restoredObject ? "ok" : "failed"));

    GameObject* objectAfterReserve = scene.CreateGameObject("After Reserve");
    Utils::Logger::LogInfo("Example",
        std::string("generated id avoids reserved range: ") +
            (objectAfterReserve->GetId() > 987654321 ? "yes" : "no"));

    if (cubeMesh && groundRenderer && groundMaterial)
    {
        Utils::Logger::LogInfo("Example",
            "cube mesh asset id: " + std::to_string(cubeMesh->GetAssetId()) +
                ", ground renderer mesh asset: " +
                std::to_string(groundRenderer->GetMeshAsset()));
        Utils::Logger::LogInfo("Example",
            std::string("mesh renderer resolves mesh by AssetId: ") +
                (groundRenderer->GetMesh() == planeMesh ? "yes" : "no"));
        Utils::Logger::LogInfo("Example",
            "ground texture asset id: " + std::to_string(groundMaterial->GetTextureAssetId()));
    }

    Utils::Logger::LogInfo(
    "Example",
        "render target resize scheduled: half size at 2s, original size at 5s");

    application.Run(scene);

#ifdef SINGULARITY_ENABLE_DEBUG
    openGlDebug.Shutdown();
    vulkanDebug.Shutdown();
#endif

    application.Destroy();

    return 0;
}

int main()
{
    try
    {
        return RunApplication();
    }
    catch (const std::exception& exception)
    {
        Utils::Logger::LogError("Example", exception.what(), Utils::LoggerErrorType::Critical);
        return 1;
    }
}
