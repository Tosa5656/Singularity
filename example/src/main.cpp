#include <singularity/singularity.h>

int main()
{
    Singularity::ApplicationProperties applicationProperties;
    applicationProperties.title = "Example Game";
    applicationProperties.version = Singularity::Version(0, 0, 1);

    Singularity::Application application(applicationProperties);

    Singularity::WindowProperties properties;
    properties.title = "Example Game(Singularity)";
    properties.width = 1280;
    properties.height = 720;
    properties.api = Singularity::GraphicsAPI::OpenGL;
    properties.resizable = true;
    properties.hight_dpi = true;

    Singularity::WindowProperties properties2;
    properties2.title = "Example Game 2(Singularity)";
    properties2.width = 1280;
    properties2.height = 720;
    properties2.api = Singularity::GraphicsAPI::Vulkan;
    properties2.resizable = true;
    properties2.hight_dpi = true;

    Singularity::Window* window = application.CreateWindow(properties);
    Singularity::Window* window2 = application.CreateWindow(properties2);

    while (application.IsRunning())
    {
        application.PollEvents();

        if (!window->IsMinimized())
            window->Update();

        if (!window2->IsMinimized())
            window2->Update();
    }

    application.Destroy();

    return 0;
}