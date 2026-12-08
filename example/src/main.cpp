#include <singularity/singularity.h>
#include <singularity/utils/logger.h>

#include <exception>
#include <vector>

#include <app.h>
#include <rotator.h>
#include <target_resizer.h>

using namespace Singularity;
using namespace Singularity::Scene;
using namespace Singularity::Components;
using namespace Singularity::Input;

static int RunApplication()
{
    ApplicationProperties applicationProperties;
    applicationProperties.title = "Example Game";
    applicationProperties.version = Version(0, 3, 4);

    Application application(applicationProperties);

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

    Utils::Logger::LogInfo(
        "Example",
        "render targets attached: OpenGL " + std::to_string(openGlRenderTarget.GetWidth()) + "x" +
            std::to_string(openGlRenderTarget.GetHeight()) + ", Vulkan " +
            std::to_string(vulkanRenderTarget.GetWidth()) + "x" + std::to_string(vulkanRenderTarget.GetHeight()) +
            " (on-screen display of the targets arrives with ImGui in 0.4.0)");

    Singularity::Scene::Scene scene("Example Scene");

    GameObject* cameraObject = scene.CreateGameObject("Camera");
    cameraObject->GetTransform()->SetLocalPosition(glm::vec3(0.0f, 2.0f, 7.0f));
    Camera* cameraA = cameraObject->AddComponent<Camera>();
    cameraA->SetLookAt(glm::vec3(0.0f, 1.0f, 0.0f));
    GameObject* cameraBObject = scene.CreateGameObject("Camera B");
    cameraBObject->GetTransform()->SetLocalPosition(glm::vec3(0.0f, 2.0f, -7.0f));
    Camera* cameraB = cameraBObject->AddComponent<Camera>();
    cameraB->SetLookAt(glm::vec3(0.0f, 1.0f, 0.0f));

    GameObject* sunObject = scene.CreateGameObject("Sun");
    sunObject->GetTransform()->SetLocalRotationEuler(glm::vec3(-55.0f, -35.0f, 0.0f));
    Light* sun = sunObject->AddComponent<Light>();
    sun->SetType(LightType::Directional);
    sun->SetColor(glm::vec3(1.0f, 0.96f, 0.9f));
    sun->SetIntensity(1.1f);
    sun->SetAmbient(glm::vec3(0.12f));

    GameObject* lampObject = scene.CreateGameObject("Lamp");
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

    GameObject* ground = scene.CreateGameObject("Ground");
    ground->GetTransform()->SetLocalPosition(glm::vec3(0.0f, 0.0f, 0.0f));
    MeshRenderer* groundRenderer = ground->AddComponent<MeshRenderer>();
    groundRenderer->SetMesh(planeMesh);
    Material* groundMaterial = ground->AddComponent<Material>();
    groundMaterial->SetColor(glm::vec4(0.55f, 0.58f, 0.62f, 1.0f));
    groundMaterial->SetTexturePath("assets/texture.png");
    groundMaterial->SetAmbient(glm::vec3(0.6f));
    groundMaterial->SetSpecular(glm::vec3(0.15f));
    groundMaterial->SetShininess(16.0f);

    GameObject* appObject = scene.CreateGameObject("Application");
    appObject->AddComponent<AppController>(application, *window);

    std::vector<GameObject*> cubes;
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
        GameObject* cube = scene.CreateGameObject("Cube");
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

        cubes.push_back(cube);
    }

    window->SetCamera(cameraA);
    window2->SetCamera(cameraB);

    Reflection::TypeRegistry::Get().Dump();

    Utils::Logger::LogInfo("Example", std::string("camera GetTypeId() matches static kTypeId: ") + (cameraA->GetTypeId() == Camera::kTypeId ? "yes" : "no"));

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

    GameObject* helperObject = scene.CreateGameObject("Reflection Helper");
    Components::Component* created = helperObject->CreateComponent(MeshRenderer::kTypeId);
    Utils::Logger::LogInfo("Example",
        created ? "created MeshRenderer by TypeId" : "CreateComponent failed");
    helperObject->CreateComponent(1);

    Utils::Logger::LogInfo("Example",
        "camera object id: " + std::to_string(cameraObject->GetId()));
    Utils::Logger::LogInfo("Example",
        std::string("GetGameObjectById resolves camera: ") +
            (scene.GetGameObjectById(cameraObject->GetId()) == cameraObject ? "yes" : "no"));

    GameObject* restoredObject = scene.CreateGameObject(987654321, "Restored Object");
    Utils::Logger::LogInfo("Example",
        "restored object id: " + std::to_string(restoredObject->GetId()) +
            ", lookup: " +
            (scene.GetGameObjectById(987654321) == restoredObject ? "ok" : "failed"));

    GameObject* objectAfterReserve = scene.CreateGameObject("After Reserve");
    Utils::Logger::LogInfo("Example",
        std::string("generated id avoids reserved range: ") +
            (objectAfterReserve->GetId() > 987654321 ? "yes" : "no"));

    Utils::Logger::LogInfo("Example",
        "cube mesh asset id: " + std::to_string(cubeMesh->GetAssetId()) +
            ", ground renderer mesh asset: " +
            std::to_string(groundRenderer->GetMeshAsset()));
    Utils::Logger::LogInfo("Example",
        std::string("mesh renderer resolves mesh by AssetId: ") +
            (groundRenderer->GetMesh() == planeMesh ? "yes" : "no"));
    Utils::Logger::LogInfo("Example",
        "ground texture asset id: " + std::to_string(groundMaterial->GetTextureAssetId()));

    GameObject* resizerObject = scene.CreateGameObject("Render Target Resizer");
    resizerObject->AddComponent<TargetResizer>(&openGlRenderTarget, &vulkanRenderTarget);
    Utils::Logger::LogInfo(
    "Example",
        "render target resize scheduled: half size at 2s, original size at 5s");

    application.Run(scene);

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