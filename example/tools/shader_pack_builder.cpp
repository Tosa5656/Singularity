#include <singularity/utils/resources.h>

#include <cctype>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
    std::string ToLower(std::string_view value)
    {
        std::string result(value);
        for (char& character : result)
        {
            character = static_cast<char>(
                std::tolower(static_cast<unsigned char>(character)));
        }
        return result;
    }

    bool ParseShaderAPI(std::string_view value, Singularity::Utils::ShaderAPI& api)
    {
        const std::string lowered = ToLower(value);

        if (lowered == "opengl" || lowered == "gl")
            api = Singularity::Utils::ShaderAPI::OpenGL;
        else if (lowered == "vulkan" || lowered == "vk")
            api = Singularity::Utils::ShaderAPI::Vulkan;
        else if (lowered == "directx11" || lowered == "dx11")
            api = Singularity::Utils::ShaderAPI::DirectX11;
        else if (lowered == "directx12" || lowered == "dx12")
            api = Singularity::Utils::ShaderAPI::DirectX12;
        else if (lowered == "metal")
            api = Singularity::Utils::ShaderAPI::Metal;
        else
            return false;

        return true;
    }

    bool ParseShaderStage(std::string_view value, Singularity::Utils::ShaderStage& stage)
    {
        const std::string lowered = ToLower(value);

        if (lowered == "vertex" || lowered == "vert")
            stage = Singularity::Utils::ShaderStage::Vertex;
        else if (lowered == "fragment" || lowered == "frag")
            stage = Singularity::Utils::ShaderStage::Fragment;
        else if (lowered == "compute" || lowered == "comp")
            stage = Singularity::Utils::ShaderStage::Compute;
        else if (lowered == "geometry" || lowered == "geom")
            stage = Singularity::Utils::ShaderStage::Geometry;
        else
            return false;

        return true;
    }

    bool ParseSourceFormat(
        std::string_view value,
        Singularity::Utils::ShaderSourceFormat& format)
    {
        const std::string lowered = ToLower(value);

        if (lowered == "text" || lowered == "glsl")
            format = Singularity::Utils::ShaderSourceFormat::Text;
        else if (lowered == "binary" || lowered == "spirv")
            format = Singularity::Utils::ShaderSourceFormat::Binary;
        else
            return false;

        return true;
    }

    void PrintUsage()
    {
        std::cerr
            << "Usage: ShaderPackBuilder <output.spk> "
            << "<api> <stage> <format> <file> [variant] [...]" << std::endl
            << "  api: opengl, vulkan, directx11, directx12, metal" << std::endl
            << "  stage: vertex, fragment, compute, geometry" << std::endl
            << "  format: text, binary" << std::endl
            << "  variant: optional numeric shader variant (default: 0)" << std::endl;
    }
}

int main(int argc, char* argv[])
{
    if (argc < 6)
    {
        PrintUsage();
        return 1;
    }

    const std::string outputPath = argv[1];
    std::vector<Singularity::Utils::ShaderPackSource> sources;
    sources.reserve(static_cast<size_t>(argc - 2) / 4);

    int i = 2;
    while (i < argc)
    {
        if (i + 3 >= argc)
        {
            std::cerr << "Incomplete shader source description near '" << argv[i] << '\'' << std::endl;
            PrintUsage();
            return 1;
        }

        Singularity::Utils::ShaderPackSource source;
        if (!ParseShaderAPI(argv[i], source.api)
            || !ParseShaderStage(argv[i + 1], source.stage)
            || !ParseSourceFormat(argv[i + 2], source.format))
        {
            std::cerr << "Invalid shader source description: " << argv[i] << ' ' << argv[i + 1] << ' ' << argv[i + 2] << ' ' << argv[i + 3] << std::endl;
            return 1;
        }

        source.filePath = argv[i + 3];
        i += 4;

        if (i < argc && std::isdigit(static_cast<unsigned char>(argv[i][0])))
        {
            try
            {
                source.variantHash = static_cast<uint32_t>(std::stoul(argv[i], nullptr, 0));
            }
            catch (const std::exception&)
            {
                std::cerr << "Invalid shader variant: " << argv[i] << std::endl;
                return 1;
            }
            ++i;
        }

        sources.push_back(std::move(source));
    }

    try
    {
        if (!Singularity::Utils::ResourceManager::CreateShaderPack(outputPath, sources))
        {
            std::cerr << "Failed to write shader pack: " << outputPath << std::endl;
            return 1;
        }
    }
    catch (const std::exception& exception)
    {
        std::cerr << "Failed to create shader pack: " << exception.what() << std::endl;
        return 1;
    }

    std::cout << "Created shader pack with " << sources.size() << " shader(s): " << outputPath << std::endl;

    return 0;
}
