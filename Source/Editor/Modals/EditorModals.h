#pragma once

namespace Rvelent {

    struct EditorContext;

    /**
     * @brief Content-authoring modals (New Level, New Folder) owned by the editor layer.
     */
    class EditorModals {
    public:
        void Draw(EditorContext& ctx);

    private:
        int m_NewLevelTemplateIdx = 2;
        char m_NewLevelName[128] = "NewLevel";
        char m_NewFolderName[128] = "NewFolder";
    };

}
