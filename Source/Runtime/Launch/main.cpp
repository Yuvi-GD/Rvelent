#include <filesystem>
#include <string>
#include <string_view>

#include "Kernel/Diagnostics/Log.h"
#include "Kernel/KernelHost/RvelentEngine.h"
#include "Runtime/Project/Project.h"
#include "Runtime/Simulation/SimulationSession.h"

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

    Rvelent::SimulationSession session;
    session.BindKernel(engine);

    Rvelent::BootSpec bootSpec;
    bootSpec.role = Rvelent::WorkspaceRole::Game;
    bootSpec.windowProps = {.title = "Rvelent Game", .width = 1280, .height = 720};

    std::filesystem::path projectArg;
    std::string stackArg;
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
        } else if (arg == "--stack") {
            stackArg = argv[i + 1];
        }
    }
    if (!stackArg.empty()) {
        bootSpec.stackProfile = stackArg;
    }

    if (auto res = engine.Initialize(bootSpec); !res) {
        RV_CORE_ERROR("Game initialization failed: {}", res.error().message);
        return -1;
    }

    session.AttachToInitializedKernel();

    if (!projectArg.empty()) {
        if (auto projRes = session.OpenProject(projectArg, false); !projRes) {
            RV_CORE_WARN("Failed to open CLI project '{}': {}", projectArg.string(), projRes.error().message);
        }
    }

    session.StartSimulation(false, false);
    engine.Run();
    session.StopSimulation(false);
    session.DetachFromKernel();
    engine.Shutdown();

    return 0;
}
