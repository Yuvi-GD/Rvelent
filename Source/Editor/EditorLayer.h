#pragma once

#include <memory>
#include <entt/entt.hpp>
#include "Runtime/Engine/Layer.h"

namespace Diligent {
    class ImGuiImplDiligent;
}

namespace Rvelent {

    struct KeyPressedEvent;
    struct EntitySelectedEvent;

    class EditorLayer final : public Layer {
    public:
        EditorLayer();
        ~EditorLayer() override;

        void OnAttach(RvelentEngine& engine) override;
        void OnDetach() override;
        void OnUpdate(float deltaTime) override;
        void OnUIRender() override;
        void OnRawEvent(const void* nativeEvent) override;

    private:
        void ApplyEditorTheme();
        void BuildDefaultDockLayout(unsigned int dockspaceId);
        void DrawMainMenuBar();
        void DrawBottomStatusBar();
        void DrawOutliner();
        void DrawDetails();
        void DrawOutputLog();
        void DrawViewport();

        void OnKeyPressed(const KeyPressedEvent& e);
        void OnEntitySelected(const EntitySelectedEvent& e);

        RvelentEngine* m_Engine = nullptr;
        std::unique_ptr<Diligent::ImGuiImplDiligent> m_ImGuiDiligent;
        entt::entity m_SelectedEntity = entt::null;
        char m_OutlinerFilter[128]{};
        bool m_LockLayout = true;
        bool m_ResetLayout = true;
        bool m_ViewportHovered = false;
    };

}
