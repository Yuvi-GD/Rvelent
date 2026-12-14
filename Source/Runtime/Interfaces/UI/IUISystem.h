#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "Runtime/Core/InterfaceId.h"
#include "Runtime/Core/Types.h"

namespace Rvelent {

    struct UIOverlayRect {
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

    enum class ViewportProjection : uint8_t {
        Perspective = 0,
        Orthographic
    };

    enum class ViewportShading : uint8_t {
        Lit = 0,
        Unlit,
        Wireframe
    };

    struct UIToolbarState {
        bool isPlaying = true;
        bool showGrid = true;
        ViewportProjection projection = ViewportProjection::Perspective;
        ViewportShading shading = ViewportShading::Lit;
    };

    /**
     * @brief Abstract Runtime UI System Interface (implemented by UI plugins such as UI_Tether).
     */
    class IUISystem {
    public:
        RV_INTERFACE_NAME(IUISystem)
        virtual ~IUISystem() = default;

        virtual void Initialize() = 0;
        virtual void Shutdown() = 0;
        virtual bool IsInitialized() const = 0;

        virtual std::vector<UIOverlayRect> EvaluateOverlay(
            float viewportWidth,
            float viewportHeight,
            float localMouseX = -1.0f,
            float localMouseY = -1.0f,
            bool mouseClicked = false,
            float fps = 0.0f) = 0;

        virtual UIToolbarState GetToolbarState() const = 0;
        virtual void SetPlaying(bool playing) = 0;
    };

}
