#include <singularity/singularity.h>
#include <singularity/utils/logger.h>

#include <chrono>
#include <exception>
#include <vector>

using namespace Singularity;
using namespace Singularity::Scene;
using namespace Singularity::Components;
using namespace Singularity::Input;

static int RunApplication()
{
    ApplicationProperties applicationProperties;
    applicationProperties.title = "Example Game";
    applicationProperties.version = Version(0, 0, 1);

    Application application(applicationProperties);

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

    Singularity::Scene::Scene scene("Example Scene");

    GameObject* cameraObject = scene.CreateGameObject("Camera");
    cameraObject->GetTransform()->SetLocalPosition(glm::vec3(0.0f, 2.0f, 7.0f));
    Camera* camera = cameraObject->AddComponent<Camera>();
    camera->SetLookAt(glm::vec3(0.0f, 1.0f, 0.0f));
    scene.SetActiveCamera(camera);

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

        Material* material = cube->AddComponent<Material>();
        material->SetColor(colors[index]);
        material->SetTexturePath("assets/texture.png");
        material->SetAmbient(glm::vec3(0.9f));
        material->SetSpecular(glm::vec3(0.65f));
        material->SetShininess(64.0f);
        material->SetRenderQueue(RenderQueue::Transparent);

        cubes.push_back(cube);
    }

    scene.Awake();
    scene.Start();

    window->SetScene(&scene);
    window2->SetScene(&scene);

    auto previousTime = std::chrono::steady_clock::now();

    while (application.IsRunning())
    {
        application.PollEvents();

        const bool wPressed = window->GetInputManager()->IsPressed(KeyCode::W) || window2->GetInputManager()->IsPressed(KeyCode::W);

        if (wPressed)
            Utils::Logger::LogInfo("Example", "W");

        const auto currentTime = std::chrono::steady_clock::now();
        const float deltaTime = std::chrono::duration<float>(currentTime - previousTime).count();
        previousTime = currentTime;

        for (size_t index = 0; index < cubes.size(); ++index)
        {
            const float angle = deltaTime * (6.0f + static_cast<float>(index) * 12.0f);
            cubes[index]->GetTransform()->RotateEuler(glm::vec3(0.0f, angle, 0.0f));
        }

        scene.Update(deltaTime);

        if (!window->IsMinimized())
            window->Update();

        if (!window2->IsMinimized())
            window2->Update();
    }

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