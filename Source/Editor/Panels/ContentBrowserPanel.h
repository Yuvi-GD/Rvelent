#pragma once

#include <filesystem>
#include <string>
#include <vector>
#include "Editor/Core/Panel.h"

namespace Rvelent {

    class ContentBrowserPanel final : public Panel {
    public:
        ContentBrowserPanel() : Panel("Content Browser") {}
        void OnDraw(EditorContext& ctx) override;

    private:
        void NavigateTo(EditorContext& ctx, const std::filesystem::path& dir, bool recordHistory = true);
        void DrawMountTree(EditorContext& ctx, const std::filesystem::path& dir, const std::string& displayLabel);

        std::vector<std::filesystem::path> m_BackHistory;
        std::vector<std::filesystem::path> m_ForwardHistory;
        std::filesystem::path m_PendingDeletePath;
        bool m_OpenDeleteConfirm = false;
        char m_Filter[128]{};
        int m_TypeFilter = 0; // 0 = All, 1 = Level, 2 = Mesh, 3 = Texture, 4 = Shader
    };

}
