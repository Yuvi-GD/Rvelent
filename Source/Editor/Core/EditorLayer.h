#pragma once

#include <memory>
#include <string>
#include <vector>
#include <entt/entt.hpp>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/ImGuiEditorUI.h"
#include "Editor/Interfaces/IEditorExtension.h"
#include "Editor/Modals/ProjectModals.h"
#include "Editor/Panels/IEditorPanel.h"
#include "Runtime/Engine/Core/Layer.h"

namespace Diligent {
    class ImGuiImplDiligent;
}

namespace Rvelent {

    struct KeyPressedEvent;
    struct EntitySelectedEvent;
    class AddonsPanel;
    class SettingsPanel;
    class UndoHistoryPanel;

    class EditorLayer final : public Layer, public IEditorHost {
    public:
        EditorLayer();
        ~EditorLayer() override;

        void OnAttach(RvelentEngine& engine) override;
        void OnDetach() override;
        void OnUpdate(float deltaTime) override;
        void OnUIRender() override;
        void OnRawEvent(const void* nativeEvent) override;

        // IEditorHost (Guarded plugin / extension interface)
        IEditorUI& GetUI() override { return m_EditorUI; }
        Scene* GetActiveScene() override;
        void RegisterPanel(Scope<IEditorPanel> panel) override;
        void RegisterSpawnItem(EditorSpawnItem item) override;
        void RegisterMenuAction(std::string_view menuName, std::string_view itemLabel, std::function<void()> callback) override;

    private:
        struct CustomMenuAction {
            std::string menuName;
            std::string itemLabel;
            std::function<void()> callback;
        };

        struct BoundEditorExtension {
            std::string moduleId;
            IEditorExtension* instance = nullptr;
            void (*destroyFn)(IEditorExtension*) = nullptr;
        };

        void BindLoadedEditorExtensions();
        void UnbindLoadedEditorExtensions();

        void BuildDefaultDockLayout(unsigned int dockspaceId);
        void DrawMainMenuBar();
        void DrawBottomStatusBar();
        void DrawRestartPrompt();

        void OpenProjectAndLoadStartup(const std::filesystem::path& rprojPath);
        void CreateNewFolder(const std::string& folderName);
        void CreateNewLevelAsset(const std::string& levelName, LevelTemplateKind templateKind, const std::filesystem::path& targetDir);
        void OpenLevel(const std::filesystem::path& path);
        void SaveCurrentLevel();
        void SyncPlayInEditorState(bool wantPlay);

        void OnKeyPressed(const KeyPressedEvent& e);
        void OnEntitySelected(const EntitySelectedEvent& e);

        EditorContext m_Context;
        ImGuiEditorUI m_EditorUI;
        std::unique_ptr<Diligent::ImGuiImplDiligent> m_ImGuiDiligent;
        std::vector<Scope<IEditorPanel>> m_Panels;
        std::vector<CustomMenuAction> m_ExtensionMenus;
        std::vector<BoundEditorExtension> m_BoundExtensions;
        AddonsPanel* m_AddonsPanel = nullptr;
        SettingsPanel* m_SettingsPanel = nullptr;
        UndoHistoryPanel* m_UndoHistoryPanel = nullptr;
        ProjectModals m_Modals;

        std::string m_SceneBackupJson;
        EngineLaunchConfig m_EngineConfigBeforeRestart;
        std::vector<std::string> m_ProjectPluginsBeforeRestart;
        std::vector<std::string> m_TrustedAddonsBeforeRestart;
        bool m_FocusContentTabOnce = false;
        bool m_FocusAddonsOnce = false;
        bool m_FocusSettingsTabOnce = false;
        bool m_FocusUndoHistoryOnce = false;
    };

}
