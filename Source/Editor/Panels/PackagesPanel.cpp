#include "Editor/Panels/PackagesPanel.h"

#include <algorithm>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Editor/Panels/SettingsPanel.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Engine/Core/ModuleRegistry.h"
#include "Runtime/Engine/Core/PackageManifest.h"
#include "Runtime/Engine/Core/RvelentEngine.h"
#include "Runtime/Engine/Project/Project.h"

namespace Rvelent {

    namespace {
        const char* KindLabel(PackageKind k) {
            switch (k) {
                case PackageKind::Module:    return "Module";
                case PackageKind::Plugin:    return "Plugin";
                case PackageKind::Extension: return "Extension";
            }
            return "Package";
        }

        const char* ScopeLabel(ModuleScope s) {
            switch (s) {
                case ModuleScope::EngineRuntime: return "EngineRuntime";
                case ModuleScope::GameRuntime:   return "GameRuntime";
                case ModuleScope::EditorOnly:    return "EditorOnly";
                case ModuleScope::DeveloperOnly: return "DeveloperOnly";
            }
            return "Unknown";
        }

        const char* StatusLabel(PackageStatus s) {
            switch (s) {
                case PackageStatus::Discovered:        return "Discovered";
                case PackageStatus::Active:            return "Active";
                case PackageStatus::Disabled:          return "Disabled";
                case PackageStatus::MissingDependency: return "Missing Dependency";
                case PackageStatus::Untrusted:         return "Untrusted";
                case PackageStatus::IncompatibleABI:   return "Incompatible ABI";
                case PackageStatus::LoadFailed:        return "Load Failed";
            }
            return "Unknown";
        }

        ImVec4 StatusColor(PackageStatus s, const EditorTheme::Palette& pal) {
            switch (s) {
                case PackageStatus::Active:
                    return pal.successBadge;
                case PackageStatus::Untrusted:
                    return pal.warningText;
                case PackageStatus::MissingDependency:
                case PackageStatus::IncompatibleABI:
                case PackageStatus::LoadFailed:
                    return ImVec4(0.95f, 0.36f, 0.36f, 1.0f);
                default:
                    return pal.textMuted;
            }
        }

        bool IsPluginEnabledInProject(std::string_view id) {
            if (!ProjectManager::HasActiveProject()) {
                return false;
            }
            const auto& enabled = ProjectManager::GetActiveProject().enabledPlugins;
            return std::find(enabled.begin(), enabled.end(), id) != enabled.end();
        }

        void SetPluginEnabledInProject(std::string_view id, bool enable) {
            if (!ProjectManager::HasActiveProject()) {
                return;
            }
            auto& enabled = ProjectManager::GetActiveProjectMutable().enabledPlugins;
            auto it = std::find(enabled.begin(), enabled.end(), id);
            if (enable && it == enabled.end()) {
                enabled.emplace_back(id);
            } else if (!enable && it != enabled.end()) {
                enabled.erase(it);
            }
            if (auto res = ProjectManager::SaveActiveProject(); !res) {
                RV_ERROR("Failed to save project plugins: {}", res.error().message);
            }
        }
    }

    void PackagesPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open || !ctx.engine) {
            return;
        }

        const auto& pal = EditorTheme::GetPalette();
        auto& registry = ctx.engine->GetModules();
        const auto& records = registry.GetPackageRecords();

        if (ImGui::Begin("Modules & Plugins", &m_Open)) {
            const char* filterTabs[] = {"All", "Modules (.rmodule)", "Plugins (.rplugin)", "Extensions (.rextension)"};
            for (int i = 0; i < 4; ++i) {
                if (i > 0) ImGui::SameLine(0.0f, 6.0f);
                if (EditorWidgets::AccentButton(filterTabs[i], m_KindFilter == i, ImVec2(0.0f, 28.0f))) {
                    m_KindFilter = i;
                }
            }

            ImGui::SameLine();
            const float searchW = 240.0f;
            const float rightX = ImGui::GetWindowContentRegionMax().x - searchW;
            if (rightX > ImGui::GetCursorPosX() + 12.0f) {
                ImGui::SetCursorPosX(rightX);
            }
            ImGui::SetNextItemWidth(searchW);
            ImGui::InputTextWithHint("##PkgSearch", "Search modules & plugins...", m_Search, sizeof(m_Search));

            ImGui::Separator();

            if (ctx.restartRequired) {
                ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.warningBg);
                ImGui::BeginChild("PkgRestartBanner", ImVec2(0.0f, 38.0f), true);
                ImGui::AlignTextToFramePadding();
                ImGui::TextColored(pal.warningText,
                                   "Module or plugin changes require restarting Rvelent Editor to take effect.");
                if (ctx.saveAndRestartFn) {
                    ImGui::SameLine();
                    const float btnW = 132.0f;
                    const float btnX = ImGui::GetWindowContentRegionMax().x - btnW;
                    if (btnX > ImGui::GetCursorPosX() + 12.0f) {
                        ImGui::SetCursorPosX(btnX);
                    }
                    if (EditorWidgets::AccentButton("Save & Restart", true, ImVec2(btnW, 0.0f))) {
                        ctx.saveAndRestartFn();
                    }
                }
                ImGui::EndChild();
                ImGui::PopStyleColor();
                ImGui::Spacing();
            }

            const float totalW = ImGui::GetContentRegionAvail().x;
            const float listW = std::max(320.0f, totalW * 0.56f);

            ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.subPanelBg);
            ImGui::BeginChild("PackageListPane", ImVec2(listW, 0.0f), true);

            const PackageRecord* selectedRecord = nullptr;
            for (const auto& rec : records) {
                if (m_KindFilter == 1 && rec.manifest.kind != PackageKind::Module) continue;
                if (m_KindFilter == 2 && rec.manifest.kind != PackageKind::Plugin) continue;
                if (m_KindFilter == 3 && rec.manifest.kind != PackageKind::Extension) continue;

                if (m_Search[0] != '\0') {
                    const bool match = EditorTheme::ContainsCaseInsensitive(rec.manifest.displayName, m_Search) ||
                                       EditorTheme::ContainsCaseInsensitive(rec.manifest.id, m_Search) ||
                                       EditorTheme::ContainsCaseInsensitive(rec.manifest.description, m_Search);
                    if (!match) continue;
                }

                if (m_SelectedId.empty()) {
                    m_SelectedId = rec.manifest.id;
                }
                const bool isSelected = (m_SelectedId == rec.manifest.id);
                if (isSelected) {
                    selectedRecord = &rec;
                }

                ImGui::PushID(rec.manifest.id.c_str());
                ImGui::PushStyleColor(ImGuiCol_ChildBg, isSelected ? pal.cardSelectedBg : pal.cardBg);
                ImGui::BeginChild("PkgCard", ImVec2(0.0f, 64.0f), true, ImGuiWindowFlags_NoScrollbar);

                if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    m_SelectedId = rec.manifest.id;
                    selectedRecord = &rec;
                }

                ImGui::TextUnformatted(rec.manifest.displayName.empty() ? rec.manifest.id.c_str() : rec.manifest.displayName.c_str());
                ImGui::SameLine();
                ImGui::TextDisabled("(%s  v%s)", KindLabel(rec.manifest.kind), rec.manifest.version.c_str());

                const float actionX = ImGui::GetWindowContentRegionMax().x - 146.0f;
                ImGui::SameLine();
                if (actionX > ImGui::GetCursorPosX() + 8.0f) {
                    ImGui::SetCursorPosX(actionX);
                }

                if (rec.status == PackageStatus::Untrusted) {
                    if (EditorWidgets::AccentButton("Review & Trust...", true, ImVec2(138.0f, 22.0f))) {
                        m_PendingTrustId = rec.manifest.id;
                        m_OpenTrustModal = true;
                    }
                } else if (rec.manifest.kind == PackageKind::Module && !rec.manifest.provides.empty()) {
                    const std::string& primaryIface = rec.manifest.provides.front();
                    auto it = ctx.engineConfig.activeModules.find(primaryIface);
                    const bool isConfiguredActive = (it != ctx.engineConfig.activeModules.end() && it->second == rec.manifest.id);
                    if (isConfiguredActive) {
                        ImGui::TextColored(pal.successBadge, "Active Provider");
                    } else {
                        if (ImGui::Button("Use Provider", ImVec2(138.0f, 22.0f))) {
                            for (const auto& iface : rec.manifest.provides) {
                                ctx.engineConfig.activeModules[iface] = rec.manifest.id;
                            }
                            SettingsPanel::SaveEngineConfig(ctx);
                            ctx.restartRequired = true;
                        }
                    }
                } else if ((rec.manifest.kind == PackageKind::Plugin || rec.manifest.kind == PackageKind::Extension) &&
                           !rec.isBuiltin && ProjectManager::HasActiveProject()) {
                    bool enabled = IsPluginEnabledInProject(rec.manifest.id);
                    if (ImGui::Checkbox("Enabled", &enabled)) {
                        SetPluginEnabledInProject(rec.manifest.id, enabled);
                        ctx.restartRequired = true;
                    }
                } else {
                    ImGui::TextColored(StatusColor(rec.status, pal), "%s", StatusLabel(rec.status));
                }

                ImGui::TextColored(StatusColor(rec.status, pal), "%s", StatusLabel(rec.status));
                if (!rec.manifest.description.empty()) {
                    ImGui::SameLine();
                    ImGui::TextDisabled("- %s", rec.manifest.description.c_str());
                }

                ImGui::EndChild();
                ImGui::PopStyleColor();
                ImGui::PopID();
            }

            if (records.empty()) {
                ImGui::TextDisabled("No modules, plugins, or extensions discovered.");
            }

            ImGui::EndChild();
            ImGui::PopStyleColor();

            ImGui::SameLine();

            ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.panelBg);
            ImGui::BeginChild("PackageDetailsPane", ImVec2(0.0f, 0.0f), true);
            if (selectedRecord) {
                const auto& m = selectedRecord->manifest;
                ImGui::TextUnformatted(m.displayName.empty() ? m.id.c_str() : m.displayName.c_str());
                ImGui::TextDisabled("ID: %s   |   Version: %s   |   Kind: %s   |   Scope: %s",
                                    m.id.c_str(), m.version.c_str(), KindLabel(m.kind), ScopeLabel(m.scope));
                ImGui::Separator();

                ImGui::Text("Status:");
                ImGui::SameLine();
                ImGui::TextColored(StatusColor(selectedRecord->status, pal), "%s", StatusLabel(selectedRecord->status));
                if (!selectedRecord->statusMessage.empty()) {
                    ImGui::TextWrapped("%s", selectedRecord->statusMessage.c_str());
                }

                if (!m.description.empty()) {
                    ImGui::Spacing();
                    ImGui::TextWrapped("%s", m.description.c_str());
                }

                ImGui::Spacing();
                if (EditorWidgets::BeginSection("Interfaces & Dependencies", true)) {
                    if (EditorWidgets::BeginPropertyTable("PkgProps", 148.0f)) {
                        auto listToStr = [](const std::vector<std::string>& items) -> std::string {
                            if (items.empty()) return "None";
                            std::string out;
                            for (size_t i = 0; i < items.size(); ++i) {
                                if (i > 0) out += ", ";
                                out += items[i];
                            }
                            return out;
                        };

                        EditorWidgets::PropertyLabel("Provides");
                        ImGui::TextWrapped("%s", listToStr(m.provides).c_str());

                        EditorWidgets::PropertyLabel("Requires Modules");
                        ImGui::TextWrapped("%s", listToStr(m.requiresModules).c_str());

                        EditorWidgets::PropertyLabel("Requires Interfaces");
                        ImGui::TextWrapped("%s", listToStr(m.requiresInterfaces).c_str());

                        EditorWidgets::PropertyLabel("Capabilities");
                        ImGui::TextWrapped("%s", listToStr(m.capabilities).c_str());

                        EditorWidgets::PropertyLabel("Binary Stem");
                        ImGui::TextUnformatted(m.binaryStem.empty() ? "(Built-in / Content only)" : m.binaryStem.c_str());

                        EditorWidgets::PropertyLabel("Manifest");
                        ImGui::TextWrapped("%s", m.manifestPath.string().c_str());

                        EditorWidgets::EndPropertyTable();
                    }
                }

                if (!m.binaryStem.empty() && !selectedRecord->isBuiltin) {
                    ImGui::Spacing();
                    if (EditorWidgets::BeginSection("Security & Trust", true)) {
                        auto& trust = registry.GetTrustStore();
                        const bool trusted = trust.IsTrusted(m.id);
                        ImGui::Text("Trust Status:");
                        ImGui::SameLine();
                        ImGui::TextColored(trusted ? pal.successBadge : pal.warningText,
                                           trusted ? "Trusted in Config/TrustedPackages.json" : "Untrusted (Blocked)");
                        if (trusted) {
                            if (ImGui::Button("Revoke Trust")) {
                                trust.SetTrusted(m.id, false);
                                trust.Save();
                                ctx.restartRequired = true;
                            }
                        } else {
                            if (EditorWidgets::AccentButton("Review & Trust...")) {
                                m_PendingTrustId = m.id;
                                m_OpenTrustModal = true;
                            }
                        }
                    }
                }
            } else {
                ImGui::TextDisabled("Select a module, plugin, or extension to inspect its manifest.");
            }
            ImGui::EndChild();
            ImGui::PopStyleColor();
        }
        ImGui::End();

        DrawTrustModal(ctx);
    }

    void PackagesPanel::DrawTrustModal(EditorContext& ctx) {
        if (m_OpenTrustModal) {
            ImGui::OpenPopup("Approve Native Package?");
            m_OpenTrustModal = false;
        }

        const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(520.0f, 0.0f), ImGuiCond_Appearing);

        if (ImGui::BeginPopupModal("Approve Native Package?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            const auto& pal = EditorTheme::GetPalette();
            auto& registry = ctx.engine->GetModules();
            const PackageRecord* target = nullptr;
            for (const auto& rec : registry.GetPackageRecords()) {
                if (rec.manifest.id == m_PendingTrustId) {
                    target = &rec;
                    break;
                }
            }

            if (!target) {
                ImGui::TextDisabled("Package '%s' is no longer available.", m_PendingTrustId.c_str());
                if (ImGui::Button("Close", ImVec2(100.0f, 0.0f))) {
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
                return;
            }

            const auto& m = target->manifest;
            ImGui::TextColored(pal.warningText, "Security Review Required");
            ImGui::TextWrapped("This native package loads compiled binary code into the Rvelent process. "
                               "Only trust packages from sources you verify.");
            ImGui::Separator();

            if (EditorWidgets::BeginPropertyTable("TrustProps", 130.0f)) {
                EditorWidgets::PropertyLabel("Package");
                ImGui::Text("%s (%s)", m.displayName.c_str(), m.id.c_str());

                EditorWidgets::PropertyLabel("Kind / Version");
                ImGui::Text("%s  v%s", KindLabel(m.kind), m.version.c_str());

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
                trust.Save();
                if ((m.kind == PackageKind::Plugin || m.kind == PackageKind::Extension) &&
                    ProjectManager::HasActiveProject()) {
                    SetPluginEnabledInProject(m.id, true);
                }
                ctx.restartRequired = true;
                RV_INFO("Trusted native package '{}' (restart Rvelent to load)", m.id);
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
