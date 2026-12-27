#include <filesystem>
#include <fstream>
#include <sstream>
#include <string_view>

#include <nlohmann/json.hpp>
#include "Editor/Core/EditorLayer.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/KernelHost/RvelentEngine.h"
#include "Runtime/Project/ProjectSession.h"

#if defined(_WIN32)
extern "C" {
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

static void LoadStartupWindowConfig(Rvelent::WindowProps& props) {
    auto dir = std::filesystem::current_path();
    for (int i = 0; i < 6; ++i) {
        const auto cfgPath = dir / "Config" / "EngineConfig.json";
        if (std::ifstream in(cfgPath, std::ios::binary); in) {
            try {
                std::ostringstream ss;
                ss << in.rdbuf();
                const auto j = nlohmann::json::parse(ss.str());
                props.width = j.value("defaultWindowWidth", props.width);
                props.height = j.value("defaultWindowHeight", props.height);
                props.vsync = j.value("defaultVSync", props.vsync);
            } catch (...) {}
            return;
        }
        if (!dir.has_parent_path() || dir.parent_path() == dir) break;
        dir = dir.parent_path();
    }
}

int main(int argc, char** argv) {
    Rvelent::WindowProps windowProps{.title = "Rvelent Editor", .width = 1600, .height = 900, .borderless = true};
    LoadStartupWindowConfig(windowProps);

    Rvelent::RvelentEngine engine;
    if (argc > 0 && argv[0]) {
        engine.SetExecutablePath(argv[0]);
    }

    Rvelent::ProjectSession session;
    session.BindKernel(engine);

    if (auto res = engine.Initialize(windowProps, true); !res) {
        RV_CORE_ERROR("Engine initialization failed: {}", res.error().message);
        return -1;
    }

    session.AttachToInitializedKernel();

    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string_view(argv[i]) == "--project") {
            const std::filesystem::path rprojPath(argv[i + 1]);
            if (auto projRes = session.OpenProject(rprojPath, true); !projRes) {
                RV_CORE_WARN("Failed to open CLI project '{}': {}", rprojPath.string(), projRes.error().message);
            }
            break;
        }
    }

    engine.PushLayer(Rvelent::CreateScope<Rvelent::EditorLayer>());
    engine.Run();
    session.DetachFromKernel();
    engine.Shutdown();

    return 0;
}
