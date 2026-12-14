#include <filesystem>
#include <string_view>

#include "Editor/EditorLayer.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Engine/Core/RvelentEngine.h"

#if defined(_WIN32)
extern "C" {
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

int main(int argc, char** argv) {
    Rvelent::RvelentEngine engine;

    if (auto res = engine.Initialize({.title = "Rvelent Editor", .width = 1600, .height = 900}); !res) {
        RV_CORE_ERROR("Engine initialization failed: {}", res.error().message);
        return -1;
    }

    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string_view(argv[i]) == "--project") {
            const std::filesystem::path rprojPath(argv[i + 1]);
            if (auto projRes = engine.OpenProject(rprojPath); !projRes) {
                RV_CORE_WARN("Failed to open CLI project '{}': {}", rprojPath.string(), projRes.error().message);
            }
            break;
        }
    }

    engine.PushLayer(Rvelent::CreateScope<Rvelent::EditorLayer>());
    engine.Run();
    engine.Shutdown();

    return 0;
}
