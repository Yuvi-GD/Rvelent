#pragma once

#include <memory>

#include "Runtime/Interfaces/Render/IEditorRenderBridge.h"

namespace Diligent {
    class ImGuiImplDiligent;
}

namespace Rvelent {

    class DiligentEditorBridge final : public IEditorRenderBridge {
    public:
        DiligentEditorBridge();
        ~DiligentEditorBridge() override;

        bool Initialize(IWindow& window, IRenderer& renderer) override;
        void NewFrame(uint32_t width, uint32_t height) override;
        void Render(IRenderer& renderer) override;
        void ProcessRawEvent(const void* nativeEvent) override;
        void Shutdown() override;

    private:
        std::unique_ptr<Diligent::ImGuiImplDiligent> m_ImGuiDiligent;
        bool m_Initialized = false;
    };

}
