#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Engine/Core/RvelentEngine.h"

int main(int argc, char** argv) {
    Rvelent::RvelentEngine engine;
    if (argc > 0 && argv[0]) {
        engine.SetExecutablePath(argv[0]);
    }

    Rvelent::BootSpec spec;
    spec.role = Rvelent::WorkspaceRole::Headless;
    spec.requireWindow = false;
    spec.requireRenderer = false;
    spec.allowExternalAddons = false;

    if (auto res = engine.Initialize(spec); !res) {
        RV_CORE_ERROR("Headless Program initialization failed: {}", res.error().message);
        return -1;
    }

    engine.GetScheduler().Schedule(
        Rvelent::UpdateStage::Update,
        Rvelent::UpdatePriority::Medium,
        "ProgramTick",
        [&engine](float) {
            RV_INFO("[RvelentProgram] Headless Kernel tick completed");
            engine.RequestExit();
        });

    engine.Run();
    engine.Shutdown();
    return 0;
}
