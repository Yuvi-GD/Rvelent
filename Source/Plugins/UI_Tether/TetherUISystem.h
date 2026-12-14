#pragma once

#include "Runtime/Interfaces/UI/IUISystem.h"

namespace Rvelent {

    class TetherUISystem final : public IUISystem {
    public:
        TetherUISystem() = default;
        ~TetherUISystem() override;

        void Initialize() override;
        void Shutdown() override;
        bool IsInitialized() const override { return m_Initialized; }

        std::vector<UIOverlayRect> EvaluateOverlay(
            float viewportWidth,
            float viewportHeight,
            float localMouseX = -1.0f,
            float localMouseY = -1.0f,
            bool mouseClicked = false,
            float fps = 0.0f) override;

        UIToolbarState GetToolbarState() const override { return {m_IsPlaying, m_ShowGrid, m_Projection, m_Shading}; }
        void SetPlaying(bool playing) override;

    private:
        bool m_Initialized = false;
        uint64_t m_RootPanel = 0;
        uint64_t m_PerspectiveBtn = 0;
        uint64_t m_LitBtn = 0;
        uint64_t m_PlayButton = 0;
        uint64_t m_GridButton = 0;
        bool m_IsPlaying = true;
        bool m_ShowGrid = true;
        ViewportProjection m_Projection = ViewportProjection::Perspective;
        ViewportShading m_Shading = ViewportShading::Lit;
    };

}
