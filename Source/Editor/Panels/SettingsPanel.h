#pragma once

#include "Editor/Panels/IEditorPanel.h"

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
        int m_CategoryIdx = 0; // 0 = Preferences, 1 = Project, 2 = Configuration
    };

}
