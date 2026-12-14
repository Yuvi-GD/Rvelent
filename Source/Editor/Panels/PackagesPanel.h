#pragma once

#include <string>

#include "Editor/Panels/IEditorPanel.h"

namespace Rvelent {

    class PackagesPanel final : public IEditorPanel {
    public:
        PackagesPanel() { m_Open = false; }

        std::string_view GetTitle() const override { return "Modules & Plugins"; }
        void OnDraw(EditorContext& ctx) override;

    private:
        void DrawTrustModal(EditorContext& ctx);

        int m_KindFilter = 0; // 0 = All, 1 = Modules, 2 = Plugins, 3 = Extensions
        char m_Search[128]{};
        std::string m_SelectedId;
        std::string m_PendingTrustId;
        bool m_OpenTrustModal = false;
    };

}
