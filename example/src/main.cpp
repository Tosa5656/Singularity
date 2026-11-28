#include <singularity/singularity.h>

int main()
{
    Singularity::ApplicationProperties applicationProperties;
    applicationProperties.title = "Example Game";
    applicationProperties.version = Singularity::Version(0, 0, 1);
    applicationProperties.api = Singularity::GraphicsAPI::OpenGL;

    Singularity::Application application(applicationProperties);

    Singularity::WindowProperties properties;
    properties.title = "Example Game(Singularity)";
    properties.width = 1280;
    properties.height = 720;
    properties.api = Singularity::GraphicsAPI::OpenGL;
    properties.resizable = true;
    properties.hight_dpi = true;

    Singularity::Window* window = application.CreateWindow(properties);

    while (application.IsRunning())
    {
        application.PollEvents();

        if (!window->IsMinimized())
            window->Update();
    }

    application.Destroy();

    return 0;
}