#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Engine/Core/RvelentEngine.h"
#include "Game/GameLayer.h"

#if defined(_WIN32)
extern "C" {
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

int main() {
    Rvelent::RvelentEngine engine;

    if (auto res = engine.Initialize({.title = "Rvelent Game", .width = 1280, .height = 720}); !res) {
        RV_CORE_ERROR("Game initialization failed: {}", res.error().message);
        return -1;
    }

    engine.PushLayer(Rvelent::CreateScope<Rvelent::GameLayer>());
    engine.Run();
    engine.Shutdown();

    return 0;
}
