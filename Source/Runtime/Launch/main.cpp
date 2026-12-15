#include <filesystem>
#include <string_view>

#include "Game/GameLayer.h"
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
    if (argc > 0 && argv[0]) {
        engine.SetExecutablePath(argv[0]);
    }

    Rvelent::BootSpec bootSpec;
    bootSpec.role = Rvelent::WorkspaceRole::Game;
    bootSpec.windowProps = {.title = "Rvelent Game", .width = 1280, .height = 720};

    std::filesystem::path projectArg;
    for (int i = 1; i + 1 < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--profile") {
            if (auto prof = Rvelent::BootProfileIO::LoadFromFile(argv[i + 1])) {
                bootSpec = *prof;
            } else {
                RV_CORE_WARN("{}", prof.error().message);
            }
        } else if (arg == "--project") {
            projectArg = argv[i + 1];
        }
    }

    if (auto res = engine.Initialize(bootSpec); !res) {
        RV_CORE_ERROR("Game initialization failed: {}", res.error().message);
        return -1;
    }

    if (!projectArg.empty()) {
        if (auto projRes = engine.OpenProject(projectArg); !projRes) {
            RV_CORE_WARN("Failed to open CLI project '{}': {}", projectArg.string(), projRes.error().message);
        }
    }

    engine.PushLayer(Rvelent::CreateScope<Rvelent::GameLayer>());
    engine.Run();
    engine.Shutdown();

    return 0;
}
