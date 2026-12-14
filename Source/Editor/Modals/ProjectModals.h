#pragma once

namespace Rvelent {

    struct EditorContext;

    class ProjectModals {
    public:
        void Draw(EditorContext& ctx);

    private:
        char m_NewLevelName[64] = "NewLevel";
        char m_NewFolderName[64] = "NewFolder";
        char m_NewProjectName[64] = "MyProject";
        char m_OpenProjectPathBuf[512]{};

        int m_NewLevelTemplateIdx = 2; // 0 = Blank, 1 = BasicLit, 2 = Showcase
        int m_SelectedTemplateIdx = 0;
        int m_SelectedLocalProjectIdx = 0;
    };

}
