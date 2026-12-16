#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"
#include "Kernel/KernelHost/RvelentEngine.h"
#include "Runtime/Project/Project.h"
#include "Runtime/Simulation/SimulationSession.h"

int main(int argc, char** argv) {
    Rvelent::RvelentEngine engine;
    if (argc > 0 && argv[0]) {
        engine.SetExecutablePath(argv[0]);
    }

    Rvelent::SimulationSession session;
    session.BindKernel(engine);

    Rvelent::BootSpec spec;
    spec.role = Rvelent::WorkspaceRole::Headless;
    spec.requireWindow = false;
    spec.requireRenderer = false;
    spec.allowExternalAddons = !engine.IsShippingBuild();

    std::filesystem::path projectArg;
    std::filesystem::path levelArg;
    std::string stackArg;
    int simulateSteps = 1;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--profile" && i + 1 < argc) {
            if (auto prof = Rvelent::BootProfileIO::LoadFromFile(argv[++i])) {
                spec = *prof;
                spec.role = Rvelent::WorkspaceRole::Headless;
                spec.requireWindow = false;
                spec.requireRenderer = false;
            } else {
                RV_CORE_WARN("{}", prof.error().message);
            }
        } else if (arg == "--project" && i + 1 < argc) {
            projectArg = argv[++i];
        } else if (arg == "--level" && i + 1 < argc) {
            levelArg = argv[++i];
        } else if (arg == "--simulate-steps" && i + 1 < argc) {
            simulateSteps = std::max(1, std::atoi(argv[++i]));
        } else if (arg == "--stack" && i + 1 < argc) {
            stackArg = argv[++i];
        }
    }
    if (!stackArg.empty()) {
        spec.stackProfile = stackArg;
    }

    if (auto res = engine.Initialize(spec); !res) {
        RV_CORE_ERROR("Headless Program initialization failed: {}", res.error().message);
        return -1;
    }

    session.AttachToInitializedKernel();

    if (!projectArg.empty()) {
        if (auto projRes = session.OpenProject(projectArg, false); !projRes) {
            RV_CORE_WARN("Failed to open CLI project '{}': {}", projectArg.string(), projRes.error().message);
        }
    }

    if (!levelArg.empty()) {
        if (auto lvlRes = session.LoadLevel(levelArg); !lvlRes) {
            RV_CORE_WARN("Failed to load CLI level '{}': {}", levelArg.string(), lvlRes.error().message);
        }
    } else if (Rvelent::ProjectManager::HasActiveProject()) {
        const auto startup = Rvelent::VFS::Resolve(Rvelent::ProjectManager::GetActiveProject().startupLevel);
        if (std::filesystem::exists(startup)) {
            if (auto lvlRes = session.LoadLevel(startup); !lvlRes) {
                RV_CORE_WARN("Failed to load startup level '{}': {}", startup.string(), lvlRes.error().message);
            }
        }
    }

    session.StartSimulation(false, false);

    int remaining = simulateSteps;
    engine.GetScheduler().Schedule(
        Rvelent::UpdateStage::Update,
        Rvelent::UpdatePriority::Medium,
        "ProgramHeadlessRunner",
        [&engine, &session, &remaining](float) {
            if (--remaining <= 0) {
                const size_t entities = session.GetWorld() ? session.GetWorld()->GetEntityCount() : 0;
                RV_INFO("[RvelentProgram] Headless simulation completed (entities={})", entities);
                engine.RequestExit();
            }
        });

    engine.Run();
    session.StopSimulation(false);
    session.DetachFromKernel();
    engine.Shutdown();
    return 0;
}
