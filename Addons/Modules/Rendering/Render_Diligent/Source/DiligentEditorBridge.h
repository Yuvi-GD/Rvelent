#pragma once

#include <memory>

#include "Interfaces/Render/IEditorRenderBridge.h"

#ifdef RVELENT_HAS_EDITOR_BRIDGE
namespace Diligent {
    class ImGuiImplDiligent;
}
#endif

namespace Rvelent {

    class DiligentEditorBridge final : public IEditorRenderBridge {
    public:
        DiligentEditorBridge();
        ~DiligentEditorBridge() override;

        bool Initialize(PlatformWindow& window, IRenderer& renderer) override;
        void NewFrame(uint32_t width, uint32_t height) override;
        void Render(IRenderer& renderer) override;
        void ProcessRawEvent(const void* nativeEvent) override;
        void Shutdown() override;

    private:
#ifdef RVELENT_HAS_EDITOR_BRIDGE
        std::unique_ptr<Diligent::ImGuiImplDiligent> m_ImGuiDiligent;
#endif
        bool m_Initialized = false;
    };

}
