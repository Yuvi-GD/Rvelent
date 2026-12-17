#pragma once

#include <string>

#include "Interfaces/Editor/IEditorPanel.h"

namespace Rvelent {

    struct AddonRecord;

    class AddonsPanel final : public IEditorPanel {
    public:
        AddonsPanel() { m_Open = false; }

        std::string_view GetTitle() const override { return "Add-ons"; }
        void OnDraw(EditorContext& ctx) override;

    private:
        bool IsAddonChecked(const AddonRecord& record, const EditorContext& ctx) const;
        bool CanToggleAddon(const AddonRecord& record, const EditorContext& ctx) const;
        void HandleAddonToggle(EditorContext& ctx, const AddonRecord& record, bool wantEnable);

        void DrawAddonCard(EditorContext& ctx, const AddonRecord& record);
        void DrawTrustModal(EditorContext& ctx);

        int m_SegmentIdx = 0; // 0 = Interfaces, 1 = Modules, 2 = Frameworks, 3 = Extensions, 4 = Plugins
        std::string m_SelectedCategory; // Empty = All
        char m_Search[128]{};
        std::string m_ExpandedAddonId;
        std::string m_PendingTrustId;
        bool m_OpenTrustModal = false;
    };

}
