#pragma once

#include "Interfaces/Editor/IEditorPanel.h"

namespace Rvelent {

    class SettingsPanel final : public IEditorPanel {
    public:
        SettingsPanel() { m_Open = false; }

        std::string_view GetTitle() const override { return "Settings"; }
        void OnDraw(EditorContext& ctx) override;

        static void LoadAllConfigs(EditorContext& ctx);
        static void SavePreferences(const EditorContext& ctx);
        static void SaveEngineConfig(const EditorContext& ctx);

    private:
        int m_SegmentIdx = 0;     // 0 = Preferences, 1 = Project, 2 = Configuration
        int m_SubCategoryIdx = 0; // 0 = All, 1..N = Subcategories for active segment
        char m_Search[128]{};
    };

}
