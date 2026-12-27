#pragma once

#include <filesystem>
#include <string>
#include <vector>
#include <imgui.h>

#include "Editor/Core/Window.h"
#include "Editor/Project/ProjectManager.h"

namespace Rvelent {

    struct EditorContext;

    /**
     * @brief Project Browser window shown full-window at startup and as a popup modal in-editor.
     */
    class ProjectModal {
    public:
        void DrawProjectBrowser(EditorContext& ctx, bool startupMode);
        void Draw(EditorContext& ctx);

    private:
        void RefreshProjectLists(const EditorContext& ctx);
        void DrawBrowserLayout(EditorContext& ctx, bool startupMode, bool insidePopup);
        void DrawSidebar(const EditorContext& ctx, float width, float height);
        void DrawMain(EditorContext& ctx, bool startupMode, bool insidePopup, const ImVec2& size);
        void DrawHeader(float headerHeight);
        void DrawProjectList(EditorContext& ctx, bool insidePopup, float contentHeight);
        void DrawNewProjectForm(EditorContext& ctx, float contentHeight);
        void DrawFooter(EditorContext& ctx, bool startupMode, bool insidePopup, float footerHeight);

        void OpenProject(EditorContext& ctx, const std::filesystem::path& rprojPath, bool insidePopup);
        void CreateProject(EditorContext& ctx, bool insidePopup);

        Window m_StartupWindow;
        int m_BrowserTabIdx = 0; // 0 = Recent Projects, 1 = All Projects, 2 = New Project (Templates)
        int m_SelectedRecentIdx = 0;
        int m_SelectedTrackedIdx = 0;
        int m_SelectedTemplateIdx = 0;

        char m_Search[128] = "";
        char m_NewProjectName[128] = "MyRvelentGame";
        char m_NewProjectLocation[512] = "";

        std::string m_LastError;
        std::string m_ValidationMessage;
        std::string m_FooterStatus;
        std::filesystem::path m_SelectedOpenPath;
        bool m_SelectedIsMissing = false;
        bool m_CanOpenSelected = false;
        bool m_CanCreateProject = false;
        bool m_ListsLoaded = false;

        std::vector<TrackedProjectEntry> m_RecentProjects;
        std::vector<TrackedProjectEntry> m_TrackedProjects;
        std::vector<ProjectTemplateInfo> m_Templates;
    };

}
