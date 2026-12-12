#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Rvelent {

    struct TetherOverlayRect {
        float x = 0.0f;
        float y = 0.0f;
        float width = 0.0f;
        float height = 0.0f;
        uint32_t bgColor = 0;
        uint32_t borderColor = 0;
        float borderWidth = 0.0f;
        float rounding = 0.0f;
        std::string label;
        bool isButton = false;
        bool alignRight = false;
    };

    struct TetherToolbarState {
        bool isPlaying = true;
        bool showGrid = true;
    };

    /**
     * @brief Hosts Tether UI's ECS-driven runtime UI layer inside RvelentRuntime.
     */
    class TetherHost {
    public:
        static void Initialize();
        static void Shutdown();
        static bool IsInitialized();
        static uint64_t GetRootPanelId();

        static std::vector<TetherOverlayRect> EvaluateOverlay(
            float viewportWidth,
            float viewportHeight,
            float localMouseX = -1.0f,
            float localMouseY = -1.0f,
            bool mouseClicked = false,
            float fps = 0.0f);

        static TetherToolbarState GetToolbarState();
    };

}
