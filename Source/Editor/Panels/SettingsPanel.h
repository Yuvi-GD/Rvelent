#pragma once

#include "Editor/Core/Panel.h"
#include "Kernel/Services/AddonManifest.h"

namespace Rvelent {

    class AddonSettingsRegistry;
    struct AddonSettingsSection;

    class SettingsPanel final : public Panel {
    public:
        SettingsPanel() : Panel("Settings", false) {}
        void OnDraw(EditorContext& ctx) override;

        static void LoadAllConfigs(EditorContext& ctx);
        static void SavePreferences(const EditorContext& ctx);
        static void SaveEngineConfig(const EditorContext& ctx);

    private:
        void DrawAddonSettingsSection(EditorContext& ctx, AddonSettingsSection* section, bool& restartRequired);

        int m_SegmentIdx = 0;         // 0 = Preferences, 1 = Project, 2 = Configuration
        int m_SubCategoryIdx = 0;     // 0 = All Sections, 1..N = Subcategories for active segment
        std::string m_SelectedAddonId; // Specific addon ID when viewing individual add-on section
        char m_Search[128]{};
    };

}
