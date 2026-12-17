#include "Editor/Modals/ProjectModals.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Editor/Project/EditorProjectManager.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"
#include "Kernel/KernelHost/RvelentEngine.h"
#include "Runtime/Project/Project.h"

namespace Rvelent {

    namespace {
        struct BrowserCardItem {
            std::string title;
            std::string subtitle;
            std::string description;
            std::string location;
            ImVec4 accent;
            bool missing = false;
            bool removable = false;
        };

        void DrawCardGridWithInspector(
            const char* tableId,
            const std::vector<BrowserCardItem>& items,
            int& selectedIdx,
            float bodyH,
            const std::function<void(int)>& onDoubleClick = {},
            const std::function<void(int)>& onRemove = {}) {

            const auto& pal = EditorTheme::GetPalette();
            if (!items.empty() && (selectedIdx < 0 || selectedIdx >= static_cast<int>(items.size()))) {
                selectedIdx = 0;
            }

            if (ImGui::BeginTable(tableId, 2, ImGuiTableFlags_BordersInnerV)) {
                ImGui::TableSetupColumn("Cards", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Inspector", ImGuiTableColumnFlags_WidthFixed, 230.0f);
                ImGui::TableNextRow();

                ImGui::TableSetColumnIndex(0);
                ImGui::BeginChild("CardsGrid", ImVec2(0.0f, bodyH));
                if (items.empty()) {
                    ImGui::TextDisabled("No items found.");
                } else {
                    constexpr float cardW = 176.0f;
                    constexpr float cardH = 84.0f;
                    const int cols = std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x / (cardW + 10.0f)));
                    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
                        if (i % cols != 0) ImGui::SameLine(0.0f, 10.0f);
                        const auto& item = items[i];
                        const bool sel = (i == selectedIdx);

                        ImGui::PushID(i);
                        const ImVec2 pos = ImGui::GetCursorScreenPos();
                        if (ImGui::InvisibleButton("##Card", ImVec2(cardW, cardH))) {
                            selectedIdx = i;
                        }
                        const bool hovered = ImGui::IsItemHovered();
                        if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && onDoubleClick) {
                            onDoubleClick(i);
                        }

                        ImDrawList* dl = ImGui::GetWindowDrawList();
                        const ImVec2 pMax(pos.x + cardW, pos.y + cardH);
                        const ImVec4 bg = sel ? pal.cardSelectedBg : (hovered ? pal.cardHover : pal.cardBg);
                        const ImVec4 brd = sel ? pal.selectionBorder : pal.cardBorder;
                        dl->AddRectFilled(pos, pMax, EditorTheme::ToCol32(bg), 4.0f);
                        dl->AddRectFilled(pos, ImVec2(pMax.x, pos.y + 3.0f), EditorTheme::ToCol32(item.accent), 4.0f, ImDrawFlags_RoundCornersTop);
                        dl->AddRect(pos, pMax, EditorTheme::ToCol32(brd), 4.0f, 0, sel ? 1.5f : 1.0f);

                        dl->AddText(ImVec2(pos.x + 12.0f, pos.y + 16.0f),
                                    EditorTheme::ToCol32(item.missing ? pal.textMuted : pal.textPrimary),
                                    item.title.c_str());
                        dl->AddText(ImVec2(pos.x + 12.0f, pos.y + 42.0f), EditorTheme::ToCol32(pal.textMuted), item.subtitle.c_str());
                        ImGui::PopID();
                    }
                }
                ImGui::EndChild();

                ImGui::TableSetColumnIndex(1);
                ImGui::BeginChild("CardsInfo", ImVec2(0.0f, bodyH));
                if (!items.empty()) {
                    const auto& active = items[selectedIdx];
                    ImGui::TextColored(pal.accentHover, "%s", active.title.c_str());
                    ImGui::Separator();
                    ImGui::Spacing();
                    if (!active.description.empty()) {
                        ImGui::TextWrapped("%s", active.description.c_str());
                        ImGui::Spacing();
                    }
                    if (!active.location.empty()) {
                        ImGui::TextDisabled("Location");
                        ImGui::TextWrapped("%s", active.location.c_str());
                    }
                    if (active.missing) {
                        ImGui::Spacing();
                        ImGui::TextColored(pal.warningText, "Moved or missing on disk.");
                    }
                    if (onRemove && active.removable) {
                        ImGui::Spacing();
                        if (ImGui::SmallButton("Remove from List")) {
                            onRemove(selectedIdx);
                        }
                    }
                }
                ImGui::EndChild();
                ImGui::EndTable();
            }
        }
    }

    void ProjectModals::DrawProjectBrowserBody(EditorContext& ctx, bool startupMode, bool insidePopup) {
        const auto& pal = EditorTheme::GetPalette();

        if (EditorWidgets::AccentButton("Recent", m_BrowserTabIdx == 0, ImVec2(132.0f, 28.0f))) {
            m_BrowserTabIdx = 0;
        }
        ImGui::SameLine(0.0f, 8.0f);
        if (EditorWidgets::AccentButton("All Projects", m_BrowserTabIdx == 1, ImVec2(132.0f, 28.0f))) {
            m_BrowserTabIdx = 1;
        }
        ImGui::SameLine(0.0f, 8.0f);
        if (EditorWidgets::AccentButton("New Project", m_BrowserTabIdx == 2, ImVec2(132.0f, 28.0f))) {
            m_BrowserTabIdx = 2;
        }

        ImGui::SameLine();
        const float rightBtnW = startupMode ? 196.0f : 110.0f;
        const float rightX = ImGui::GetWindowContentRegionMax().x - rightBtnW;
        if (rightX > ImGui::GetCursorPosX() + 12.0f) {
            ImGui::SetCursorPosX(rightX);
        }
        if (ImGui::Button("Browse...", ImVec2(110.0f, 28.0f)) && ctx.browseProjectDialogFn) {
            ctx.browseProjectDialogFn();
            if (insidePopup) ImGui::CloseCurrentPopup();
        }
        if (startupMode) {
            ImGui::SameLine();
            if (ImGui::Button("Exit", ImVec2(78.0f, 28.0f)) && ctx.engine) {
                ctx.engine->RequestExit();
            }
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const float bodyH = std::max(180.0f, ImGui::GetContentRegionAvail().y - 52.0f);

        auto drawProjectList = [&](const char* tableId,
                                   const std::vector<TrackedProjectEntry>& projects,
                                   int& selectedIdx,
                                   const std::string& fallbackDescription) {
            std::vector<BrowserCardItem> cards;
            cards.reserve(projects.size());
            for (const auto& p : projects) {
                cards.push_back(BrowserCardItem{
                    .title = p.name,
                    .subtitle = p.existsOnDisk ? p.projectDir.filename().string() : std::string("Missing"),
                    .description = p.description.empty() ? fallbackDescription : p.description,
                    .location = p.rprojPath.string(),
                    .accent = p.existsOnDisk ? pal.accentPrimary : pal.warningBg,
                    .missing = !p.existsOnDisk,
                    .removable = true
                });
            }

            auto openSelected = [&](int idx) {
                if (idx < 0 || idx >= static_cast<int>(projects.size())) return;
                if (!projects[idx].existsOnDisk) return;
                if (ctx.openProjectFn) {
                    ctx.openProjectFn(projects[idx].rprojPath);
                    if (insidePopup) ImGui::CloseCurrentPopup();
                }
            };

            DrawCardGridWithInspector(tableId, cards, selectedIdx, bodyH, openSelected, [&](int idx) {
                if (idx < 0 || idx >= static_cast<int>(projects.size())) return;
                EditorProjectManager::RemoveTrackedProject(projects[idx].rprojPath);
                selectedIdx = 0;
            });

            ImGui::Separator();
            ImGui::Spacing();
            const bool canOpen = selectedIdx >= 0 &&
                                 selectedIdx < static_cast<int>(projects.size()) &&
                                 projects[selectedIdx].existsOnDisk;
            if (!canOpen) ImGui::BeginDisabled();
            if (EditorWidgets::AccentButton("Open", true, ImVec2(130.0f, 0.0f)) && canOpen) {
                openSelected(selectedIdx);
            }
            if (!canOpen) ImGui::EndDisabled();
            if (insidePopup) {
                ImGui::SameLine();
                if (ImGui::Button("Cancel", ImVec2(110.0f, 0.0f))) {
                    ImGui::CloseCurrentPopup();
                }
            }
        };

        if (m_BrowserTabIdx == 0) {
            const int limit = std::clamp(ctx.preferences.maxRecentProjects, 1, 50);
            const auto recentProjects = EditorProjectManager::GetRecentProjects(static_cast<size_t>(limit));
            drawProjectList("RecentProjSplit", recentProjects, m_SelectedRecentIdx, "Recently opened Rvelent project.");
        } else if (m_BrowserTabIdx == 1) {
            const auto trackedProjects = EditorProjectManager::GetAllTrackedProjects();
            drawProjectList("TrackedProjSplit", trackedProjects, m_SelectedTrackedIdx, "Tracked Rvelent project.");
        } else {
            const auto templates = EditorProjectManager::DiscoverTemplates();
            if (m_NewProjectLocation[0] == '\0') {
                const std::string defaultLoc = VFS::GetProjectsRoot().string();
                std::snprintf(m_NewProjectLocation, sizeof(m_NewProjectLocation), "%s", defaultLoc.c_str());
            }
            const std::string locationStr(m_NewProjectLocation);

            std::vector<BrowserCardItem> cards;
            cards.reserve(templates.size());
            for (const auto& t : templates) {
                cards.push_back(BrowserCardItem{
                    .title = t.name,
                    .subtitle = "Template",
                    .description = t.description.empty() ? "Starter project template." : t.description,
                    .location = (std::filesystem::path(locationStr) / m_NewProjectName).string(),
                    .accent = pal.successBadge
                });
            }

            DrawCardGridWithInspector("TplBrowserSplit", cards, m_SelectedTemplateIdx, bodyH);

            ImGui::Separator();
            ImGui::Spacing();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Location");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(440.0f);
            ImGui::InputText("##NewProjLocation", m_NewProjectLocation, sizeof(m_NewProjectLocation));

            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Project Name");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(260.0f);
            const bool enterPressed = ImGui::InputText("##NewProjName", m_NewProjectName, sizeof(m_NewProjectName), ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::SameLine();

            const bool canCreate = !templates.empty() && m_NewProjectName[0] != '\0' && m_NewProjectLocation[0] != '\0';
            if (!canCreate) ImGui::BeginDisabled();
            if (EditorWidgets::GreenAddButton("Create", ImVec2(130.0f, 0.0f)) || (canCreate && enterPressed)) {
                const int tplIdx = std::clamp(m_SelectedTemplateIdx, 0, static_cast<int>(templates.size()) - 1);
                auto res = EditorProjectManager::CreateProjectFromTemplate(
                    templates[tplIdx].templateDir,
                    m_NewProjectName,
                    std::filesystem::path(m_NewProjectLocation));
                if (res && ctx.openProjectFn) {
                    ctx.openProjectFn(res->projectFilePath);
                    if (insidePopup) ImGui::CloseCurrentPopup();
                } else if (!res) {
                    RV_ERROR("Project creation failed: {}", res.error().message);
                }
            }
            if (!canCreate) ImGui::EndDisabled();

            if (insidePopup) {
                ImGui::SameLine();
                if (ImGui::Button("Cancel", ImVec2(110.0f, 0.0f))) {
                    ImGui::CloseCurrentPopup();
                }
            }
        }
    }

    void ProjectModals::DrawProjectBrowser(EditorContext& ctx, bool startupMode) {
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        const ImVec2 winSize(std::min(880.0f, vp->WorkSize.x - 40.0f), std::min(560.0f, vp->WorkSize.y - 40.0f));
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + (vp->WorkSize.x - winSize.x) * 0.5f,
                                       vp->WorkPos.y + (vp->WorkSize.y - winSize.y) * 0.5f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(winSize, ImGuiCond_Always);

        const ImGuiWindowFlags winFlags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
        if (ImGui::Begin("Project Browser", nullptr, winFlags)) {
            DrawProjectBrowserBody(ctx, startupMode, false);
        }
        ImGui::End();
    }

    void ProjectModals::Draw(EditorContext& ctx) {
        if (ctx.openNewLevelModal) {
            ImGui::OpenPopup("New Level");
            ctx.openNewLevelModal = false;
        }
        if (ctx.openNewFolderModal) {
            ImGui::OpenPopup("New Folder");
            ctx.openNewFolderModal = false;
        }
        if (ctx.openProjectBrowserModal) {
            m_BrowserTabIdx = ctx.requestedProjectTab;
            ImGui::OpenPopup("Project Browser");
            ctx.openProjectBrowserModal = false;
        }

        const auto& pal = EditorTheme::GetPalette();

        // 1. Unified Project Browser Window
        ImGui::SetNextWindowSize(ImVec2(840.0f, 520.0f), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("Project Browser", nullptr, ImGuiWindowFlags_NoResize)) {
            DrawProjectBrowserBody(ctx, false, true);
            ImGui::EndPopup();
        }

        // 2. Unified New Level Window (Matches Project Browser 2-column card + inspector + footer)
        ImGui::SetNextWindowSize(ImVec2(760.0f, 440.0f), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("New Level", nullptr, ImGuiWindowFlags_NoResize)) {
            const std::vector<BrowserCardItem> levelCards{
                {"Blank",       "Empty",     "Clean blank scene with only a starting camera.",                        "", pal.textMuted},
                {"Basic Lit",   "Starter",   "Atmospheric sky, directional sunlight, and floor platform.",         "", pal.accentPrimary},
                {"Basic Scene", "Showcase",  "Sky atmosphere, floor platform, directional sun, and sample meshes.", "", pal.successBadge},
            };

            const float bodyH = std::max(180.0f, ImGui::GetContentRegionAvail().y - 52.0f);
            DrawCardGridWithInspector("NewLevelSplit", levelCards, m_NewLevelTemplateIdx, bodyH, [&](int idx) {
                if (ctx.createLevelFn) {
                    ctx.createLevelFn(m_NewLevelName, static_cast<LevelTemplateKind>(idx), {});
                    ImGui::CloseCurrentPopup();
                }
            });

            ImGui::Separator();
            ImGui::Spacing();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Level Name");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(260.0f);
            const bool enterPressed = ImGui::InputText("##NewLevelName", m_NewLevelName, sizeof(m_NewLevelName), ImGuiInputTextFlags_EnterReturnsTrue);

            ImGui::SameLine();
            if ((EditorWidgets::GreenAddButton("Create", ImVec2(120.0f, 0.0f)) || enterPressed) && ctx.createLevelFn) {
                ctx.createLevelFn(m_NewLevelName, static_cast<LevelTemplateKind>(std::clamp(m_NewLevelTemplateIdx, 0, 2)), {});
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(110.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // 3. New Folder Window
        if (ImGui::BeginPopupModal("New Folder", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Folder Name");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(240.0f);
            const bool enterPressed = ImGui::InputText("##NewFolderName", m_NewFolderName, sizeof(m_NewFolderName), ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::Spacing();

            if ((EditorWidgets::GreenAddButton("Create", ImVec2(110.0f, 0.0f)) || enterPressed) && ctx.createFolderFn) {
                ctx.createFolderFn(m_NewFolderName);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(110.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

}
