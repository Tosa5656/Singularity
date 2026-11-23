#include <singularity/singularity.h>

int main()
{
    Singularity::WindowProperties properties;
    properties.title = "Example Game(Singularity)";
    properties.width = 1280;
    properties.height = 720;
    properties.api = Singularity::GraphicsAPI::Vulkan;
    properties.resizable = true;
    properties.hight_dpi = true;

    Singularity::Window window(properties);

    while(!window.ShouldClose())
    {
        window.PollEvents();

        if(!window.IsMinimized())
        {
            window.Update();
        }
    }

    return 0;
}