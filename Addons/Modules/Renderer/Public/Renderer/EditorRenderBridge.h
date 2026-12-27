#pragma once

#include <cstdint>

#include "Core/InterfaceId.h"

namespace Rvelent {

    class PlatformWindow;
    class IRenderer;

    /**
     * @brief Abstract Editor UI platform/render bridge.
     * Isolates EditorLayer from concrete windowing (SDL3) and GPU (DiligentCore) backends.
     */
    class IEditorRenderBridge {
    public:
        RV_INTERFACE_NAME(IEditorRenderBridge)
        virtual ~IEditorRenderBridge() = default;

        virtual bool Initialize(PlatformWindow& window, IRenderer& renderer) = 0;
        virtual void NewFrame(uint32_t width, uint32_t height) = 0;
        virtual void Render(IRenderer& renderer) = 0;
        virtual void ProcessRawEvent(const void* nativeEvent) = 0;
        virtual void Shutdown() = 0;
    };

}
