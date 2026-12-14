#pragma once

#include <cstdint>
#include <functional>
#include <string_view>

#include "Runtime/Core/InterfaceId.h"
#include "Runtime/Core/Types.h"

namespace Rvelent {

    class IAssetImporter;
    class Scene;

    struct RenderInitParams {
        void* nativeWindowHandle = nullptr; // HWND, NSWindow*, X11 Window, etc.
        uint32_t width = 1600;
        uint32_t height = 900;
        bool vsync = true;
        IAssetImporter* assetImporter = nullptr;
    };

    /**
     * @brief Abstract Renderer Hardware/Pipeline Interface.
     *
     * Keeps Diligent, Wicked, Filament, or SDL_GPU completely isolated
     * behind a single runtime contract.
     */
    class IRenderer {
    public:
        RV_INTERFACE_NAME(IRenderer)
        using UIOverlayCallback = std::function<void()>;

        virtual ~IRenderer() = default;

        virtual Result<void> Initialize(const RenderInitParams& params) = 0;
        virtual void Shutdown() = 0;

        virtual void BeginFrame() = 0;
        virtual void RenderScene(const Scene& scene) = 0;
        virtual void EndFrame() = 0;

        virtual void Resize(uint32_t width, uint32_t height) = 0;
        virtual void ResizeViewport(uint32_t width, uint32_t height) = 0;
        virtual void SetGridVisible(bool visible) = 0;
        virtual void SetScenePaused(bool paused) = 0;
        virtual void SetOrthographic(bool ortho) = 0;
        virtual void SetShadingMode(uint8_t mode) = 0; // 0 = Lit, 1 = Unlit, 2 = Wireframe
        virtual std::string_view GetBackendName() const = 0;

        // Optional hook for Editor/Runtime UI overlays (e.g. ImGui or Tether)
        virtual void SetUIOverlayCallback(UIOverlayCallback callback) = 0;

        // Opaque backend handles for external UI/plugin integration
        virtual void* GetNativeDevice() const = 0;
        virtual void* GetNativeContext() const = 0;
        virtual void* GetNativeSwapChain() const = 0;
        virtual void* GetViewportTexture() const = 0;
    };

}
