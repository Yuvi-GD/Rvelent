#pragma once

#include <memory>
#include <string>
#include <vector>
#include <entt/entt.hpp>

#include "Editor/Core/EditorContext.h"
#include "Editor/Modals/ProjectModals.h"
#include "Editor/Panels/IEditorPanel.h"
#include "Runtime/Engine/Core/Layer.h"

namespace Diligent {
    class ImGuiImplDiligent;
}

namespace Rvelent {

    struct KeyPressedEvent;
    struct EntitySelectedEvent;
    class SettingsPanel;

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
        void BuildDefaultDockLayout(unsigned int dockspaceId);
        void DrawMainMenuBar();
        void DrawBottomStatusBar();

        void OpenProjectAndLoadStartup(const std::filesystem::path& rprojPath);
        void CreateNewFolder(const std::string& folderName);
        void CreateNewLevelAsset(const std::string& levelName, LevelTemplateKind templateKind, const std::filesystem::path& targetDir);
        void OpenLevel(const std::filesystem::path& path);
        void SaveCurrentLevel();
        void SyncPlayInEditorState(bool wantPlay);

        void OnKeyPressed(const KeyPressedEvent& e);
        void OnEntitySelected(const EntitySelectedEvent& e);

        EditorContext m_Context;
        std::unique_ptr<Diligent::ImGuiImplDiligent> m_ImGuiDiligent;
        std::vector<Scope<IEditorPanel>> m_Panels;
        SettingsPanel* m_SettingsPanel = nullptr;
        ProjectModals m_Modals;

        std::string m_SceneBackupJson;
        bool m_FocusContentTabOnce = false;
        bool m_FocusSettingsTabOnce = false;
    };

}
