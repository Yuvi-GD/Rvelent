#include "Plugins/UI_Tether/TetherUISystem.h"
#include "Runtime/Core/Diagnostics/Log.h"

#include <cstdio>

#ifdef RVELENT_HAS_TETHER
    extern "C" {
        #include <tether/tether.h>
    }
    #include <tether/core/tether_components.h>
    #include <tether/core/tether_ecs.h>
    #include <tether/engine/tether_engine.h>
    #include <tether/engine/tether_layout.h>
    #include <tether/ui/tether_ui.h>
    #include <tether/ui/widgets/tether_button.h>
#endif

namespace Rvelent {

#ifdef RVELENT_HAS_TETHER
    Scope<IUISystem> IUISystem::CreateDefault() {
        return CreateScope<TetherUISystem>();
    }
#endif

    namespace {
#ifdef RVELENT_HAS_TETHER
        uint32_t PackABGR(Tether_Color c) {
            return static_cast<uint32_t>(c.r) |
                   (static_cast<uint32_t>(c.g) << 8) |
                   (static_cast<uint32_t>(c.b) << 16) |
                   (static_cast<uint32_t>(c.a) << 24);
        }
#endif
    }

    TetherUISystem::~TetherUISystem() {
        Shutdown();
    }

    void TetherUISystem::Initialize() {
        if (m_Initialized) {
            return;
        }
#ifdef RVELENT_HAS_TETHER
        tether_init(nullptr);

        m_RootPanel = tether_ui_panel(TETHER_INVALID_TUID);
        tether_ui_set_container(m_RootPanel, TETHER_FLOW_ROW);
        tether_ui_set_content_align(m_RootPanel, TETHER_ALIGN_START, TETHER_ALIGN_CENTER);

        if (auto* shape = static_cast<Tether_Shape*>(tether_ecs_get_component(m_RootPanel, TETHER_COMPONENT_SHAPE))) {
            shape->bg_color = {20, 21, 24, 255};
            shape->border_color = {40, 42, 48, 255};
            shape->border_width = 1.0f;
            shape->border_radius = {0.0f, 0.0f, 0.0f, 0.0f};
        }

        m_PerspectiveBtn = tether_ui_button(m_RootPanel);
        tether_ui_set_button_label(m_PerspectiveBtn, "Perspective");
        tether_ui_set_button_color(m_PerspectiveBtn, {38, 40, 46, 255});

        m_LitBtn = tether_ui_button(m_RootPanel);
        tether_ui_set_button_label(m_LitBtn, "Lit");
        tether_ui_set_button_color(m_LitBtn, {38, 40, 46, 255});

        m_PlayButton = tether_ui_button(m_RootPanel);
        tether_ui_set_button_label(m_PlayButton, "Stop");
        tether_ui_set_button_color(m_PlayButton, {195, 58, 58, 255});

        m_GridButton = tether_ui_button(m_RootPanel);
        tether_ui_set_button_label(m_GridButton, "Grid: ON");
        tether_ui_set_button_color(m_GridButton, {44, 48, 56, 255});

        m_Initialized = true;
        RV_CORE_INFO("UI_Tether plugin initialized (root TUID={})", m_RootPanel);
#else
        RV_CORE_WARN("UI_Tether disabled in build");
#endif
    }

    void TetherUISystem::Shutdown() {
        if (!m_Initialized) {
            return;
        }
#ifdef RVELENT_HAS_TETHER
        if (m_RootPanel != TETHER_INVALID_TUID) {
            tether_ecs_destroy_entity(m_RootPanel);
            m_RootPanel = TETHER_INVALID_TUID;
        }
        tether_engine_term();
#endif
        m_Initialized = false;
    }

    void TetherUISystem::SetPlaying(bool playing) {
        m_IsPlaying = playing;
#ifdef RVELENT_HAS_TETHER
        if (m_Initialized && m_PlayButton != TETHER_INVALID_TUID) {
            tether_ui_set_button_label(m_PlayButton, m_IsPlaying ? "Stop" : "Play");
            tether_ui_set_button_color(m_PlayButton, m_IsPlaying ? Tether_Color{195, 58, 58, 255} : Tether_Color{40, 140, 78, 255});
        }
#endif
    }

    std::vector<UIOverlayRect> TetherUISystem::EvaluateOverlay(
        float viewportWidth,
        float viewportHeight,
        float localMouseX,
        float localMouseY,
        bool mouseClicked,
        float fps) {
        std::vector<UIOverlayRect> rects;
#ifdef RVELENT_HAS_TETHER
        if (!m_Initialized || m_RootPanel == TETHER_INVALID_TUID || viewportWidth <= 0.0f || viewportHeight <= 0.0f) {
            return rects;
        }

        if (auto* layout = static_cast<Tether_Layout*>(tether_ecs_get_component(m_RootPanel, TETHER_COMPONENT_LAYOUT))) {
            layout->size_box = {viewportWidth, viewportHeight};
        }
        tether_layout_process_tree(m_RootPanel, viewportWidth, viewportHeight);

        const auto* rootShape = static_cast<const Tether_Shape*>(
            tether_ecs_get_component(m_RootPanel, TETHER_COMPONENT_SHAPE));

        if (rootShape) {
            rects.push_back(UIOverlayRect{
                .x = 0.0f,
                .y = 0.0f,
                .width = viewportWidth,
                .height = viewportHeight,
                .bgColor = PackABGR(rootShape->bg_color),
                .borderColor = PackABGR(rootShape->border_color),
                .borderWidth = rootShape->border_width,
                .rounding = 0.0f,
                .label = "",
                .isButton = false
            });
        }

        const float btnY = 6.0f;
        const float btnH = viewportHeight > 12.0f ? (viewportHeight - 12.0f) : 24.0f;
        float cursorX = 10.0f;

        auto emitButton = [&](uint64_t btnId, float bw, auto onClick) {
            if (cursorX + bw > viewportWidth - 8.0f) {
                return;
            }
            const auto* shape = static_cast<const Tether_Shape*>(tether_ecs_get_component(btnId, TETHER_COMPONENT_SHAPE));
            const bool hovered = (localMouseX >= cursorX && localMouseX <= cursorX + bw &&
                                  localMouseY >= btnY && localMouseY <= btnY + btnH);
            if (hovered && mouseClicked) {
                onClick();
            }

            Tether_Color bg = shape ? shape->bg_color : Tether_Color{44, 48, 56, 255};
            if (hovered) {
                bg.r = static_cast<uint8_t>(bg.r + 22 > 255 ? 255 : bg.r + 22);
                bg.g = static_cast<uint8_t>(bg.g + 22 > 255 ? 255 : bg.g + 22);
                bg.b = static_cast<uint8_t>(bg.b + 22 > 255 ? 255 : bg.b + 22);
            }

            const char* lbl = tether_ui_get_button_label(btnId);
            rects.push_back(UIOverlayRect{
                .x = cursorX,
                .y = btnY,
                .width = bw,
                .height = btnH,
                .bgColor = PackABGR(bg),
                .borderColor = hovered ? PackABGR({90, 165, 255, 220}) : PackABGR({62, 65, 74, 220}),
                .borderWidth = 1.0f,
                .rounding = 3.0f,
                .label = lbl ? lbl : "",
                .isButton = true
            });
            cursorX += bw + 8.0f;
        };

        emitButton(m_PerspectiveBtn, 96.0f, [this]() {
            m_Projection = (m_Projection == ViewportProjection::Perspective)
                ? ViewportProjection::Orthographic
                : ViewportProjection::Perspective;
            tether_ui_set_button_label(m_PerspectiveBtn,
                m_Projection == ViewportProjection::Perspective ? "Perspective" : "Ortho");
        });
        emitButton(m_LitBtn, 78.0f, [this]() {
            const uint8_t next = (static_cast<uint8_t>(m_Shading) + 1) % 3;
            m_Shading = static_cast<ViewportShading>(next);
            const char* label = "Lit";
            if (m_Shading == ViewportShading::Unlit) label = "Unlit";
            else if (m_Shading == ViewportShading::Wireframe) label = "Wireframe";
            tether_ui_set_button_label(m_LitBtn, label);
        });
        emitButton(m_PlayButton, 68.0f, [this]() {
            SetPlaying(!m_IsPlaying);
        });
        emitButton(m_GridButton, 82.0f, [this]() {
            m_ShowGrid = !m_ShowGrid;
            tether_ui_set_button_label(m_GridButton, m_ShowGrid ? "Grid: ON" : "Grid: OFF");
        });

        if (viewportWidth > 460.0f) {
            char statsBuf[64]{};
            std::snprintf(statsBuf, sizeof(statsBuf), "D3D12  |  %.0f FPS", fps);
            rects.push_back(UIOverlayRect{
                .x = viewportWidth - 135.0f,
                .y = btnY,
                .width = 125.0f,
                .height = btnH,
                .bgColor = 0,
                .borderColor = 0,
                .borderWidth = 0.0f,
                .rounding = 0.0f,
                .label = statsBuf,
                .isButton = false,
                .alignRight = true
            });
        }
#else
        (void)viewportWidth; (void)viewportHeight;
        (void)localMouseX; (void)localMouseY; (void)mouseClicked; (void)fps;
#endif
        return rects;
    }

}
