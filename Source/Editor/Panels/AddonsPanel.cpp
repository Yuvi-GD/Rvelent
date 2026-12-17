#include "Editor/Panels/AddonsPanel.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <vector>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Interfaces/Framework/IProjectSession.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Services/AddonManifest.h"
#include "Kernel/Services/AddonRegistry.h"
#include "Kernel/KernelHost/RvelentEngine.h"

namespace Rvelent {

    namespace {
        const char* KindLabel(AddonKind k) {
            switch (k) {
                case AddonKind::Interface: return "Interface";
                case AddonKind::Module:    return "Module";
                case AddonKind::Framework: return "Framework";
                case AddonKind::Plugin:    return "Plugin";
                case AddonKind::Extension: return "Extension";
            }
            return "Add-on";
        }

        const char* StatusLabel(AddonStatus s) {
            switch (s) {
                case AddonStatus::Discovered:        return "Discovered";
                case AddonStatus::Active:            return "Active";
                case AddonStatus::Disabled:          return "Disabled";
                case AddonStatus::MissingDependency: return "Missing Dependency";
                case AddonStatus::Untrusted:         return "Approval Required";
                case AddonStatus::IncompatibleABI:   return "Incompatible ABI";
                case AddonStatus::LoadFailed:        return "Load Failed";
            }
            return "Unknown";
        }

        ImVec4 KindColor(AddonKind kind) {
            switch (kind) {
                case AddonKind::Interface: return ImVec4(0.32f, 0.78f, 0.88f, 1.0f);
                case AddonKind::Module:    return ImVec4(0.28f, 0.58f, 0.92f, 1.0f);
                case AddonKind::Framework: return ImVec4(0.24f, 0.72f, 0.86f, 1.0f);
                case AddonKind::Plugin:    return ImVec4(0.27f, 0.72f, 0.55f, 1.0f);
                case AddonKind::Extension: return ImVec4(0.69f, 0.48f, 0.90f, 1.0f);
            }
            return ImVec4(0.55f, 0.58f, 0.64f, 1.0f);
        }

        ImVec4 StatusColor(AddonStatus s, const EditorTheme::Palette& pal) {
            switch (s) {
                case AddonStatus::Active:
                    return pal.successBadge;
                case AddonStatus::Untrusted:
                    return pal.warningText;
                case AddonStatus::MissingDependency:
                case AddonStatus::IncompatibleABI:
                case AddonStatus::LoadFailed:
                    return ImVec4(0.95f, 0.36f, 0.36f, 1.0f);
                default:
                    return pal.textMuted;
            }
        }

        std::string MakeMonogram(const AddonManifest& m) {
            const std::string& src = m.displayName.empty() ? m.id : m.displayName;
            std::string out;
            bool takeNext = true;
            for (unsigned char c : src) {
                if (std::isalnum(c)) {
                    if (takeNext) {
                        out.push_back(static_cast<char>(std::toupper(c)));
                        if (out.size() == 2) break;
                        takeNext = false;
                    }
                } else {
                    takeNext = true;
                }
            }
            if (out.empty()) out = "AD";
            return out;
        }

        bool IsPluginEnabledInProject(const EditorContext& ctx, std::string_view id) {
            if (!ctx.simulation || !ctx.simulation->HasActiveProject()) {
                return false;
            }
            const auto& enabled = ctx.simulation->GetActiveProject().enabledPlugins;
            return std::find(enabled.begin(), enabled.end(), id) != enabled.end();
        }

        void SetPluginEnabledInProject(EditorContext& ctx, std::string_view id, bool enable) {
            if (!ctx.simulation || !ctx.simulation->HasActiveProject()) {
                return;
            }
            auto& enabled = ctx.simulation->GetActiveProjectMutable().enabledPlugins;
            auto it = std::find(enabled.begin(), enabled.end(), id);
            if (enable && it == enabled.end()) {
                enabled.emplace_back(id);
            } else if (!enable && it != enabled.end()) {
                enabled.erase(it);
            }
        }

        bool IsAddonDisabledInConfig(const EditorContext& ctx, std::string_view id) {
            return std::find(ctx.engineConfig.disabledAddons.begin(), ctx.engineConfig.disabledAddons.end(), id) !=
                   ctx.engineConfig.disabledAddons.end();
        }

        void SetAddonDisabledInConfig(EditorContext& ctx, std::string_view id, bool disabled) {
            auto& list = ctx.engineConfig.disabledAddons;
            auto it = std::find(list.begin(), list.end(), id);
            if (disabled && it == list.end()) {
                list.emplace_back(id);
            } else if (!disabled && it != list.end()) {
                list.erase(it);
            }
        }

        bool IsProviderSelected(const AddonManifest& manifest, const EditorContext& ctx) {
            if (manifest.provides.empty()) {
                return false;
            }
            for (const auto& iface : manifest.provides) {
                const auto it = ctx.engineConfig.activeModules.find(iface);
                if (it == ctx.engineConfig.activeModules.end() || it->second != manifest.id) {
                    return false;
                }
            }
            return true;
        }

        std::string JoinList(const std::vector<std::string>& items) {
            if (items.empty()) return "None";
            std::string out;
            for (size_t i = 0; i < items.size(); ++i) {
                if (i > 0) out += ", ";
                out += items[i];
            }
            return out;
        }

        bool MatchesAddonSearch(const AddonManifest& m, const char* search) {
            if (!search || search[0] == '\0') {
                return true;
            }
            if (EditorTheme::ContainsCaseInsensitive(m.displayName, search) ||
                EditorTheme::ContainsCaseInsensitive(m.id, search) ||
                EditorTheme::ContainsCaseInsensitive(m.description, search) ||
                EditorTheme::ContainsCaseInsensitive(m.author, search) ||
                EditorTheme::ContainsCaseInsensitive(m.category, search) ||
                EditorTheme::ContainsCaseInsensitive(m.targetAddon, search)) {
                return true;
            }
            for (const auto& t : m.tags) {
                if (EditorTheme::ContainsCaseInsensitive(t, search)) return true;
            }
            for (const auto& p : m.provides) {
                if (EditorTheme::ContainsCaseInsensitive(p, search)) return true;
            }
            return false;
        }
    }

    bool AddonsPanel::IsAddonChecked(const AddonRecord& record, const EditorContext& ctx) const {
        const auto& m = record.manifest;
        if (record.status == AddonStatus::Untrusted &&
            !ctx.engine->GetAddons().GetTrustStore().IsTrusted(m.id)) {
            return false;
        }
        if (IsAddonDisabledInConfig(ctx, m.id)) {
            return false;
        }
        if (m.kind == AddonKind::Interface) {
            return record.status == AddonStatus::Active;
        }
        if ((m.kind == AddonKind::Module || m.kind == AddonKind::Framework) && !m.provides.empty()) {
            return IsProviderSelected(m, ctx) || record.status == AddonStatus::Active;
        }
        if (m.kind == AddonKind::Plugin && m.origin == AddonOrigin::Project && !record.isBuiltin) {
            return IsPluginEnabledInProject(ctx, m.id);
        }
        if (!m.binaryStem.empty() && !record.isBuiltin) {
            return ctx.engine->GetAddons().GetTrustStore().IsTrusted(m.id);
        }
        return record.status == AddonStatus::Active;
    }

    bool AddonsPanel::CanToggleAddon(const AddonRecord& record, const EditorContext& ctx) const {
        const auto& m = record.manifest;
        if (record.status == AddonStatus::Untrusted) {
            return true;
        }
        if (m.kind == AddonKind::Interface) {
            return true;
        }
        if (m.kind == AddonKind::Module || m.kind == AddonKind::Framework) {
            return true;
        }
        if (m.kind == AddonKind::Plugin && m.origin == AddonOrigin::Project && !record.isBuiltin) {
            return ctx.simulation && ctx.simulation->HasActiveProject();
        }
        return !m.binaryStem.empty() && !record.isBuiltin;
    }

    void AddonsPanel::HandleAddonToggle(EditorContext& ctx, const AddonRecord& record, bool wantEnable) {
        const auto& m = record.manifest;
        auto& trust = ctx.engine->GetAddons().GetTrustStore();

        if (wantEnable && record.status == AddonStatus::Untrusted && !trust.IsTrusted(m.id)) {
            m_PendingTrustId = m.id;
            m_OpenTrustModal = true;
            return;
        }

        if (m.kind == AddonKind::Interface) {
            SetAddonDisabledInConfig(ctx, m.id, !wantEnable);
            if (m.requiresRestart) {
                ctx.restartRequired = true;
            }
            return;
        }

        if (m.kind == AddonKind::Module || m.kind == AddonKind::Framework) {
            SetAddonDisabledInConfig(ctx, m.id, !wantEnable);
            if (wantEnable && !m.provides.empty()) {
                for (const auto& iface : m.provides) {
                    ctx.engineConfig.activeModules[iface] = m.id;
                }
            }
            if (m.requiresRestart) {
                ctx.restartRequired = true;
            }
            return;
        }

        if (m.kind == AddonKind::Plugin && m.origin == AddonOrigin::Project && !record.isBuiltin) {
            SetPluginEnabledInProject(ctx, m.id, wantEnable);
            if (m.requiresRestart) {
                ctx.restartRequired = true;
            }
            return;
        }

        if (!m.binaryStem.empty() && !record.isBuiltin) {
            trust.SetTrusted(m.id, wantEnable);
            if (m.requiresRestart) {
                ctx.restartRequired = true;
            }
        }
    }

    void AddonsPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open || !ctx.engine) {
            return;
        }

        const auto& records = ctx.engine->GetAddons().GetAddonRecords();

        if (ImGui::Begin("Add-ons", &m_Open)) {
            const char* segmentNames[] = {"Interfaces", "Modules", "Frameworks", "Extensions", "Plugins"};
            if (EditorWidgets::SegmentedTabs(segmentNames, 5, m_SegmentIdx)) {
                m_SelectedCategory.clear();
            }

            const float searchW = 260.0f;
            ImGui::SameLine();
            const float rightX = ImGui::GetWindowContentRegionMax().x - searchW;
            if (rightX > ImGui::GetCursorPosX() + 16.0f) {
                ImGui::SetCursorPosX(rightX);
            }
            ImGui::SetNextItemWidth(searchW);
            ImGui::InputTextWithHint("##AddonSearch", "Search add-ons...", m_Search, sizeof(m_Search));
            ImGui::Separator();

            std::vector<const AddonRecord*> segmentRecords;
            std::map<std::string, std::vector<const AddonRecord*>> groupedByCategory;
            for (const auto& rec : records) {
                const bool matchesTab =
                    (m_SegmentIdx == 0 && rec.manifest.kind == AddonKind::Interface) ||
                    (m_SegmentIdx == 1 && rec.manifest.kind == AddonKind::Module) ||
                    (m_SegmentIdx == 2 && rec.manifest.kind == AddonKind::Framework) ||
                    (m_SegmentIdx == 3 && rec.manifest.kind == AddonKind::Extension) ||
                    (m_SegmentIdx == 4 && rec.manifest.kind == AddonKind::Plugin);
                if (!matchesTab) {
                    continue;
                }
                if (!MatchesAddonSearch(rec.manifest, m_Search)) {
                    continue;
                }
                segmentRecords.push_back(&rec);
                const std::string cat = rec.manifest.category.empty() ? "General" : rec.manifest.category;
                groupedByCategory[cat].push_back(&rec);
            }

            if (!m_SelectedCategory.empty() && !groupedByCategory.contains(m_SelectedCategory)) {
                m_SelectedCategory.clear();
            }

            if (ImGui::BeginTable("AddonsSplit", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
                ImGui::TableSetupColumn("Categories", ImGuiTableColumnFlags_WidthFixed, 210.0f);
                ImGui::TableSetupColumn("AddonsList", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableNextRow();

                // Left Category Sidebar
                ImGui::TableSetColumnIndex(0);
                ImGui::BeginChild("AddonCategories", ImVec2(0.0f, 0.0f));
                if (EditorWidgets::SidebarItem("All Categories", m_SelectedCategory.empty(),
                                               static_cast<int>(segmentRecords.size()), 26.0f)) {
                    m_SelectedCategory.clear();
                }
                ImGui::Spacing();

                const char* groupHeader =
                    m_SegmentIdx == 0 ? "INTERFACES" :
                    m_SegmentIdx == 1 ? "MODULES" :
                    m_SegmentIdx == 2 ? "FRAMEWORKS" :
                    m_SegmentIdx == 3 ? "EXTENSIONS" :
                                        "PLUGINS";
                ImGui::Separator();
                ImGui::TextDisabled("%s", groupHeader);

                for (const auto& [catName, catList] : groupedByCategory) {
                    ImGui::Indent(8.0f);
                    const bool isSelected = (m_SelectedCategory == catName);
                    if (EditorWidgets::SidebarItem(catName.c_str(), isSelected,
                                                   static_cast<int>(catList.size()), 24.0f)) {
                        m_SelectedCategory = catName;
                    }
                    ImGui::Unindent(8.0f);
                }
                ImGui::EndChild();

                // Right Main Area (Sectioned Cards)
                ImGui::TableSetColumnIndex(1);
                ImGui::BeginChild("AddonsBody", ImVec2(0.0f, 0.0f));

                if (segmentRecords.empty()) {
                    ImGui::TextDisabled("No %s add-ons match your filter.", segmentNames[m_SegmentIdx]);
                } else {
                    for (const auto& [catName, catList] : groupedByCategory) {
                        if (!m_SelectedCategory.empty() && m_SelectedCategory != catName) {
                            continue;
                        }
                        if (EditorWidgets::BeginSection(catName.c_str(), true)) {
                            for (const auto* rec : catList) {
                                DrawAddonCard(ctx, *rec);
                            }
                        }
                        ImGui::Spacing();
                    }
                }

                ImGui::EndChild();
                ImGui::EndTable();
            }
        }
        ImGui::End();

        DrawTrustModal(ctx);
    }

    void AddonsPanel::DrawAddonCard(EditorContext& ctx, const AddonRecord& record) {
        const auto& pal = EditorTheme::GetPalette();
        const auto& m = record.manifest;
        const ImVec4 accentCol = KindColor(m.kind);
        const bool isExpanded = (m_ExpandedAddonId == m.id);
        bool clickedInteractive = false;

        ImGui::PushID(m.id.c_str());
        ImGui::PushStyleColor(ImGuiCol_ChildBg, isExpanded ? pal.cardHover : pal.cardBg);
        ImGui::PushStyleColor(ImGuiCol_Border, isExpanded ? pal.accentPrimary : pal.cardBorder);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));

        if (ImGui::BeginChild("AddonCard", ImVec2(0.0f, 0.0f),
                              ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY)) {
            const ImVec2 cardMin = ImGui::GetWindowPos();
            const ImVec2 cardMax = ImVec2(cardMin.x + ImGui::GetWindowSize().x, cardMin.y + ImGui::GetWindowSize().y);
            ImGui::GetWindowDrawList()->AddRectFilled(
                ImVec2(cardMin.x + 1.0f, cardMin.y + 6.0f),
                ImVec2(cardMin.x + 4.5f, cardMax.y - 6.0f),
                EditorTheme::ToCol32(accentCol), 2.0f);

            const float iconSize = 56.0f; // 1:1 square matching 3-line card height
            const float rightColW = 136.0f;

            if (ImGui::BeginTable("AddonCardRow", 4, ImGuiTableFlags_NoBordersInBody | ImGuiTableFlags_NoPadOuterX)) {
                ImGui::TableSetupColumn("Enable", ImGuiTableColumnFlags_WidthFixed, 28.0f);
                ImGui::TableSetupColumn("Icon", ImGuiTableColumnFlags_WidthFixed, iconSize + 6.0f);
                ImGui::TableSetupColumn("Info", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Meta", ImGuiTableColumnFlags_WidthFixed, rightColW);
                ImGui::TableNextRow();

                // Column 0: Left Enable Checkbox (before icon)
                ImGui::TableSetColumnIndex(0);
                const float checkH = ImGui::GetFrameHeight();
                ImGui::SetCursorPosY(ImGui::GetCursorPosY() + std::max(0.0f, (iconSize - checkH) * 0.5f));
                bool checked = IsAddonChecked(record, ctx);
                const bool canToggle = CanToggleAddon(record, ctx);
                if (!canToggle) {
                    ImGui::BeginDisabled();
                    ImGui::Checkbox("##Enabled", &checked);
                    ImGui::EndDisabled();
                } else {
                    if (ImGui::Checkbox("##Enabled", &checked)) {
                        HandleAddonToggle(ctx, record, checked);
                    }
                    if (ImGui::IsItemHovered()) {
                        clickedInteractive = true;
                    }
                }

                // Column 1: 1:1 Square Preview Icon
                ImGui::TableSetColumnIndex(1);
                const std::string mono = MakeMonogram(m);
                EditorWidgets::MonogramIcon(iconSize, mono.c_str(), accentCol);

                // Column 2: Title, Description, Tags
                ImGui::TableSetColumnIndex(2);
                const char* title = m.displayName.empty() ? m.id.c_str() : m.displayName.c_str();
                ImGui::TextUnformatted(title);
                if (!m.targetAddon.empty()) {
                    ImGui::SameLine();
                    ImGui::TextDisabled("-> %s", m.targetAddon.c_str());
                }
                if (record.status != AddonStatus::Active && record.status != AddonStatus::Discovered) {
                    ImGui::SameLine();
                    ImGui::TextColored(StatusColor(record.status, pal), "[%s]", StatusLabel(record.status));
                }

                if (!m.description.empty()) {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(pal.textMuted, "%s", m.description.c_str());
                    ImGui::PopTextWrapPos();
                }

                if (!m.tags.empty() || !m.provides.empty()) {
                    ImGui::Spacing();
                    bool firstTag = true;
                    for (const auto& iface : m.provides) {
                        if (!firstTag) ImGui::SameLine(0.0f, 5.0f);
                        EditorWidgets::TagPill(iface.c_str(), accentCol);
                        firstTag = false;
                    }
                    for (const auto& tag : m.tags) {
                        if (!firstTag) ImGui::SameLine(0.0f, 5.0f);
                        EditorWidgets::TagPill(tag.c_str(), pal.textMuted);
                        firstTag = false;
                    }
                }

                // Column 3: Right-snapped Version & Author
                ImGui::TableSetColumnIndex(3);
                const std::string verStr = "v" + m.version;
                const std::string authorStr = "by " + (m.author.empty() ? std::string("Rvelent") : m.author);
                const float colStart = ImGui::GetCursorPosX();
                const float colAvail = ImGui::GetContentRegionAvail().x;
                const float verW = ImGui::CalcTextSize(verStr.c_str()).x;
                const float authW = ImGui::CalcTextSize(authorStr.c_str()).x;
                ImGui::SetCursorPosX(colStart + std::max(0.0f, colAvail - verW));
                ImGui::TextDisabled("%s", verStr.c_str());
                ImGui::SetCursorPosX(colStart + std::max(0.0f, colAvail - authW));
                ImGui::TextDisabled("%s", authorStr.c_str());

                ImGui::EndTable();
            }

            // Expandable Inline Technical Details (toggled by clicking the card slice)
            if (isExpanded) {
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();
                if (!record.statusMessage.empty() && record.status != AddonStatus::Active) {
                    ImGui::TextColored(StatusColor(record.status, pal), "%s", record.statusMessage.c_str());
                    ImGui::Spacing();
                }
                if (EditorWidgets::BeginPropertyTable("AddonDetailsTbl", 150.0f)) {
                    EditorWidgets::PropertyLabel("Add-on ID");
                    ImGui::TextUnformatted(m.id.c_str());

                    EditorWidgets::PropertyLabel("Type / Origin");
                    ImGui::Text("%s  (%s)", KindLabel(m.kind),
                                m.origin == AddonOrigin::Project ? "Project" : "Engine");

                    EditorWidgets::PropertyLabel("Requires Add-ons");
                    ImGui::TextWrapped("%s", JoinList(m.requiresAddons).c_str());

                    EditorWidgets::PropertyLabel("Requires Interfaces");
                    ImGui::TextWrapped("%s", JoinList(m.requiresInterfaces).c_str());

                    EditorWidgets::PropertyLabel("Restart Policy");
                    ImGui::TextUnformatted(m.requiresRestart ? "Requires restart" : "Hot-apply (no restart)");

                    EditorWidgets::PropertyLabel("Binary");
                    if (m.kind == AddonKind::Interface) {
                        ImGui::TextUnformatted("Interface Contract (Header Pack)");
                    } else {
                        ImGui::TextUnformatted(m.binaryStem.empty() ? "(Built-in / Content only)" : m.binaryStem.c_str());
                    }

                    if (m.kind == AddonKind::Interface && !m.exportedHeaders.empty()) {
                        EditorWidgets::PropertyLabel("Headers");
                        ImGui::TextWrapped("%s", JoinList(m.exportedHeaders).c_str());
                    }

                    EditorWidgets::PropertyLabel("Manifest");
                    ImGui::TextWrapped("%s", m.manifestPath.string().c_str());

                    EditorWidgets::EndPropertyTable();
                }
            }

            if (!clickedInteractive && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
                ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                m_ExpandedAddonId = isExpanded ? std::string{} : m.id;
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
        ImGui::PopID();
        ImGui::Spacing();
    }

    void AddonsPanel::DrawTrustModal(EditorContext& ctx) {
        if (m_OpenTrustModal) {
            ImGui::OpenPopup("Approve Native Add-on?");
            m_OpenTrustModal = false;
        }

        const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(520.0f, 0.0f), ImGuiCond_Appearing);

        if (ImGui::BeginPopupModal("Approve Native Add-on?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            const auto& pal = EditorTheme::GetPalette();
            auto& registry = ctx.engine->GetAddons();
            const AddonRecord* target = nullptr;
            for (const auto& rec : registry.GetAddonRecords()) {
                if (rec.manifest.id == m_PendingTrustId) {
                    target = &rec;
                    break;
                }
            }

            if (!target) {
                ImGui::TextDisabled("Add-on '%s' is no longer available.", m_PendingTrustId.c_str());
                if (ImGui::Button("Close", ImVec2(100.0f, 0.0f))) {
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
                return;
            }

            const auto& m = target->manifest;
            ImGui::TextColored(pal.warningText, "Security Review Required");
            ImGui::TextWrapped("This native add-on loads compiled binary code into the Rvelent process. "
                               "Only trust add-ons from sources you verify.");
            ImGui::Separator();

            if (EditorWidgets::BeginPropertyTable("TrustProps", 130.0f)) {
                EditorWidgets::PropertyLabel("Add-on");
                ImGui::Text("%s (%s)", m.displayName.c_str(), m.id.c_str());

                EditorWidgets::PropertyLabel("Type / Version");
                ImGui::Text("%s  v%s", KindLabel(m.kind), m.version.c_str());

                EditorWidgets::PropertyLabel("Author");
                ImGui::TextUnformatted(m.author.c_str());

                EditorWidgets::PropertyLabel("Binary Stem");
                ImGui::TextUnformatted(m.binaryStem.c_str());

                EditorWidgets::PropertyLabel("Manifest Path");
                ImGui::TextWrapped("%s", m.manifestPath.string().c_str());

                EditorWidgets::EndPropertyTable();
            }

            ImGui::Spacing();
            if (EditorWidgets::GreenAddButton("Trust & Enable", ImVec2(140.0f, 28.0f))) {
                auto& trust = registry.GetTrustStore();
                trust.SetTrusted(m.id, true);
                if (m.kind == AddonKind::Module && !m.provides.empty()) {
                    for (const auto& iface : m.provides) {
                        ctx.engineConfig.activeModules[iface] = m.id;
                    }
                } else if (m.kind == AddonKind::Plugin && m.origin == AddonOrigin::Project) {
                    SetPluginEnabledInProject(ctx, m.id, true);
                }
                if (m.requiresRestart) {
                    ctx.restartRequired = true;
                }
                RV_INFO("Trusted & enabled native add-on '{}'{}", m.id, m.requiresRestart ? " (restart Rvelent to load)" : "");
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(100.0f, 28.0f))) {
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }
    }

}
