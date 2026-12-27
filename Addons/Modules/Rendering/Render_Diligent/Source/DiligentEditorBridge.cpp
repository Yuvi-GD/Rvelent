#include "Addons/Modules/Rendering/Render_Diligent/Source/DiligentEditorBridge.h"

#ifdef RVELENT_HAS_EDITOR_BRIDGE

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <SDL3/SDL.h>

#include <ImGui/interface/ImGuiImplDiligent.hpp>
#include <Graphics/GraphicsEngine/interface/DeviceContext.h>
#include <Graphics/GraphicsEngine/interface/RenderDevice.h>
#include <Graphics/GraphicsEngine/interface/SwapChain.h>

#include "Core/Platform/PlatformWindow.h"
#include "Interfaces/Render/IRenderer.h"

namespace Rvelent {

    DiligentEditorBridge::DiligentEditorBridge() = default;

    DiligentEditorBridge::~DiligentEditorBridge() {
        Shutdown();
    }

    bool DiligentEditorBridge::Initialize(PlatformWindow& window, IRenderer& renderer) {
        Shutdown();

        auto* sdlWindow = static_cast<SDL_Window*>(window.GetNativeWindow());
        auto* device = static_cast<Diligent::IRenderDevice*>(renderer.GetNativeDevice());
        auto* swapChain = static_cast<Diligent::ISwapChain*>(renderer.GetNativeSwapChain());
        if (!sdlWindow || !device || !swapChain) {
            return false;
        }

        ImGui_ImplSDL3_InitForOther(sdlWindow);
        const auto& scDesc = swapChain->GetDesc();
        Diligent::ImGuiDiligentCreateInfo imguiCI{device, scDesc};
        m_ImGuiDiligent = std::make_unique<Diligent::ImGuiImplDiligent>(imguiCI);
        m_Initialized = true;
        return true;
    }

    void DiligentEditorBridge::NewFrame(uint32_t width, uint32_t height) {
        if (!m_Initialized || !m_ImGuiDiligent) {
            return;
        }
        ImGui_ImplSDL3_NewFrame();
        m_ImGuiDiligent->NewFrame(width, height, Diligent::SURFACE_TRANSFORM_IDENTITY);
    }

    void DiligentEditorBridge::Render(IRenderer& renderer) {
        if (!m_Initialized || !m_ImGuiDiligent) {
            return;
        }
        auto* context = static_cast<Diligent::IDeviceContext*>(renderer.GetNativeContext());
        if (context) {
            m_ImGuiDiligent->Render(context);
        }
    }

    void DiligentEditorBridge::ProcessRawEvent(const void* nativeEvent) {
        if (m_Initialized && nativeEvent) {
            ImGui_ImplSDL3_ProcessEvent(static_cast<const SDL_Event*>(nativeEvent));
        }
    }

    void DiligentEditorBridge::Shutdown() {
        if (!m_Initialized) {
            return;
        }
        ImGui_ImplSDL3_Shutdown();
        m_ImGuiDiligent.reset();
        m_Initialized = false;
    }

}

#else

namespace Rvelent {
    DiligentEditorBridge::DiligentEditorBridge() = default;
    DiligentEditorBridge::~DiligentEditorBridge() = default;
    bool DiligentEditorBridge::Initialize(PlatformWindow&, IRenderer&) { return false; }
    void DiligentEditorBridge::NewFrame(uint32_t, uint32_t) {}
    void DiligentEditorBridge::Render(IRenderer&) {}
    void DiligentEditorBridge::ProcessRawEvent(const void*) {}
    void DiligentEditorBridge::Shutdown() {}
}

#endif
