#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <entt/entt.hpp>
#include "Runtime/Engine/Core/Layer.h"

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
        void DrawContentBrowser();
        void DrawContentFolderTree(const std::filesystem::path& dir);
        void DrawOutputLog();
        void DrawViewport();
        void DrawModals();

        void CreateNewFolder(const std::string& folderName);
        void CreateNewLevelAsset(const std::string& levelName, const std::filesystem::path& targetDir = {});
        void OpenLevel(const std::filesystem::path& path);
        void SaveCurrentLevel();
        void SyncPlayInEditorState(bool wantPlay);

        void OnKeyPressed(const KeyPressedEvent& e);
        void OnEntitySelected(const EntitySelectedEvent& e);

        RvelentEngine* m_Engine = nullptr;
        std::unique_ptr<Diligent::ImGuiImplDiligent> m_ImGuiDiligent;
        entt::entity m_SelectedEntity = entt::null;

        char m_OutlinerFilter[128]{};
        char m_ContentFilter[128]{};
        char m_LogFilter[128]{};
        char m_NewLevelName[64] = "NewLevel";
        char m_NewFolderName[64] = "NewFolder";
        int m_ContentTypeFilter = 0; // 0 = All, 1 = Level, 2 = Mesh, 3 = Texture, 4 = Shader

        std::filesystem::path m_CurrentLevelPath;
        std::filesystem::path m_ContentCurrentDir;
        std::filesystem::path m_SelectedAssetPath;
        std::string m_SceneBackupJson;

        bool m_IsPIEPlaying = false;
        bool m_LockLayout = false;
        bool m_ResetLayout = true;
        bool m_FocusContentTabOnce = false;
        bool m_ViewportHovered = false;
        bool m_OpenNewLevelModal = false;
        bool m_OpenNewFolderModal = false;
    };

}
