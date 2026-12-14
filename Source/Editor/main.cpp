#include "Editor/EditorLayer.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Engine/Core/RvelentEngine.h"

#if defined(_WIN32)
extern "C" {
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

int main() {
    Rvelent::RvelentEngine engine;

    if (auto res = engine.Initialize({.title = "Rvelent Editor", .width = 1600, .height = 900}); !res) {
        RV_CORE_ERROR("Engine initialization failed: {}", res.error().message);
        return -1;
    }

    engine.PushLayer(Rvelent::CreateScope<Rvelent::EditorLayer>());
    engine.Run();
    engine.Shutdown();

    return 0;
}
