#pragma once

#include <string_view>

#include "Interfaces/Render/IRenderer.h"

// Diligent RHI opt-in boundary: only opaque pointer types are forward-declared here,
// so graphics add-ons can pass typed handles back to Diligent without pulling
// DiligentCore headers (and its ABI) into engine or editor translation units.
namespace Diligent {
    class IRenderDevice;
    class IDeviceContext;
    class ISwapChain;
    class ITextureView;
}

namespace Rvelent {

    struct DiligentNativeHandles {
        Diligent::IRenderDevice* device = nullptr;
        Diligent::IDeviceContext* immediateContext = nullptr;
        Diligent::ISwapChain* swapChain = nullptr;
        Diligent::ITextureView* viewportSRV = nullptr;

        bool IsValid() const { return device != nullptr && immediateContext != nullptr && swapChain != nullptr; }
    };

    /**
     * @brief Converts the backend-neutral IRenderer handles into typed Diligent RHI pointers.
     *
     * Only call this from add-ons that explicitly require Render_Diligent. The backend
     * name check keeps the cast safe when another IRenderer implementation is active.
     */
    inline DiligentNativeHandles GetDiligentNativeHandles(const IRenderer& renderer) {
        DiligentNativeHandles handles{};
        if (renderer.GetBackendName() != "DiligentEngine") {
            return handles;
        }
        handles.device = static_cast<Diligent::IRenderDevice*>(renderer.GetNativeDevice());
        handles.immediateContext = static_cast<Diligent::IDeviceContext*>(renderer.GetNativeContext());
        handles.swapChain = static_cast<Diligent::ISwapChain*>(renderer.GetNativeSwapChain());
        handles.viewportSRV = static_cast<Diligent::ITextureView*>(renderer.GetViewportTexture());
        return handles;
    }

}
