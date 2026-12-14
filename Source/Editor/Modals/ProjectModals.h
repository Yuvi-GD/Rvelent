#pragma once

namespace Rvelent {

    struct EditorContext;

    class ProjectModals {
    public:
        void DrawProjectBrowser(EditorContext& ctx, bool startupMode);
        void Draw(EditorContext& ctx);

    private:
        void DrawProjectBrowserBody(EditorContext& ctx, bool startupMode, bool insidePopup);

        int m_BrowserTabIdx = 0; // 0 = Projects, 1 = Templates
        int m_SelectedLocalProjectIdx = 0;
        int m_SelectedTemplateIdx = 0;
        int m_NewLevelTemplateIdx = 2;
        char m_NewLevelName[128] = "NewLevel";
        char m_NewFolderName[128] = "NewFolder";
        char m_NewProjectName[128] = "MyRvelentGame";
    };

}
