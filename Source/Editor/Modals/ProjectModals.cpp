#include "Editor/Modals/ProjectModals.h"

#include <algorithm>
#include <filesystem>
#include <imgui.h>
#include <SDL3/SDL.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Project/Project.h"

namespace Rvelent {

    void ProjectModals::DrawProjectBrowserBody(EditorContext& ctx, bool startupMode, bool insidePopup) {
        const auto& pal = EditorTheme::GetPalette();

        // Top toolbar row: Tabs + Browse .rproj
        EditorWidgets::AccentButton("Recent Projects", m_BrowserTabIdx == 0, ImVec2(148.0f, 30.0f))
            ? (void)(m_BrowserTabIdx = 0)
            : (void)0;
        ImGui::SameLine(0.0f, 8.0f);
        if (EditorWidgets::AccentButton("New Project", m_BrowserTabIdx == 1, ImVec2(148.0f, 30.0f))) {
            m_BrowserTabIdx = 1;
        }

        ImGui::SameLine();
        const float rightBtnW = startupMode ? 228.0f : 140.0f;
        const float rightX = ImGui::GetWindowContentRegionMax().x - rightBtnW;
        if (rightX > ImGui::GetCursorPosX() + 12.0f) {
            ImGui::SetCursorPosX(rightX);
        }
        if (ImGui::Button("Browse .rproj...", ImVec2(140.0f, 30.0f)) && ctx.browseProjectDialogFn) {
            ctx.browseProjectDialogFn();
            if (insidePopup) {
                ImGui::CloseCurrentPopup();
            }
        }
        if (startupMode) {
            ImGui::SameLine();
            if (ImGui::Button("Exit", ImVec2(80.0f, 30.0f))) {
                SDL_Event quitEvent{};
                quitEvent.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&quitEvent);
            }
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const float bodyH = std::max(180.0f, ImGui::GetContentRegionAvail().y - 54.0f);

        if (m_BrowserTabIdx == 0) {
            const auto localProjects = ProjectManager::DiscoverLocalProjects();
            if (localProjects.empty()) {
                ImGui::BeginChild("EmptyProjList", ImVec2(0.0f, bodyH));
                ImGui::Spacing();
                ImGui::TextDisabled("No local projects in Projects/. Switch to 'New Project' or click 'Browse .rproj...'.");
                ImGui::EndChild();
            } else {
                if (m_SelectedLocalProjectIdx >= static_cast<int>(localProjects.size())) {
                    m_SelectedLocalProjectIdx = 0;
                }

                if (ImGui::BeginTable("ProjectsSplit", 2, ImGuiTableFlags_BordersInnerV)) {
                    ImGui::TableSetupColumn("Grid", ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn("Inspector", ImGuiTableColumnFlags_WidthFixed, 250.0f);
                    ImGui::TableNextRow();

                    ImGui::TableSetColumnIndex(0);
                    ImGui::BeginChild("ProjectsGridPane", ImVec2(0.0f, bodyH));
                    constexpr float cardW = 220.0f;
                    constexpr float cardH = 98.0f;
                    const int cols = std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x / (cardW + 10.0f)));
                    for (int i = 0; i < static_cast<int>(localProjects.size()); ++i) {
                        if (i % cols != 0) ImGui::SameLine(0.0f, 10.0f);
                        const auto& proj = localProjects[i];
                        const bool sel = (i == m_SelectedLocalProjectIdx);

                        ImGui::PushID(i);
                        const ImVec2 pos = ImGui::GetCursorScreenPos();
                        if (ImGui::InvisibleButton("##ProjCard", ImVec2(cardW, cardH))) {
                            m_SelectedLocalProjectIdx = i;
                        }
                        const bool hovered = ImGui::IsItemHovered();
                        if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && ctx.openProjectFn) {
                            ctx.openProjectFn(proj.projectFilePath);
                            if (insidePopup) ImGui::CloseCurrentPopup();
                        }

                        ImDrawList* dl = ImGui::GetWindowDrawList();
                        const ImVec2 pMax(pos.x + cardW, pos.y + cardH);
                        const ImVec4 bg = sel ? pal.cardSelectedBg : (hovered ? pal.cardHover : pal.cardBg);
                        const ImVec4 brd = sel ? pal.selectionBorder : pal.cardBorder;
                        dl->AddRectFilled(pos, pMax, EditorTheme::ToCol32(bg), 4.0f);
                        dl->AddRectFilled(pos, ImVec2(pMax.x, pos.y + 3.0f), EditorTheme::ToCol32(pal.accentPrimary), 4.0f, ImDrawFlags_RoundCornersTop);
                        dl->AddRect(pos, pMax, EditorTheme::ToCol32(brd), 4.0f, 0, sel ? 1.5f : 1.0f);

                        dl->AddText(ImVec2(pos.x + 12.0f, pos.y + 14.0f), EditorTheme::ToCol32(pal.textPrimary), proj.name.c_str());
                        dl->AddText(ImVec2(pos.x + 12.0f, pos.y + 38.0f), EditorTheme::ToCol32(pal.textMuted), proj.projectDir.filename().string().c_str());
                        dl->PushClipRect(ImVec2(pos.x + 12.0f, pos.y + 62.0f), ImVec2(pMax.x - 10.0f, pMax.y - 8.0f), true);
                        dl->AddText(ImVec2(pos.x + 12.0f, pos.y + 64.0f), EditorTheme::ToCol32(pal.textMuted), proj.startupLevel.c_str());
                        dl->PopClipRect();
                        ImGui::PopID();
                    }
                    ImGui::EndChild();

                    ImGui::TableSetColumnIndex(1);
                    ImGui::BeginChild("ProjectsInspectorPane", ImVec2(0.0f, bodyH));
                    const auto& activeSel = localProjects[m_SelectedLocalProjectIdx];
                    ImGui::TextColored(pal.accentHover, "%s", activeSel.name.c_str());
                    ImGui::Separator();
                    ImGui::Spacing();
                    ImGui::TextDisabled("Startup Level");
                    ImGui::TextWrapped("%s", activeSel.startupLevel.c_str());
                    ImGui::Spacing();
                    ImGui::TextDisabled("GameManager");
                    ImGui::TextUnformatted(activeSel.gameManagerClass.c_str());
                    ImGui::Spacing();
                    ImGui::TextDisabled("Path");
                    ImGui::TextWrapped("%s", activeSel.projectFilePath.string().c_str());
                    ImGui::EndChild();

                    ImGui::EndTable();
                }
            }

            ImGui::Separator();
            ImGui::Spacing();
            const bool canOpen = !localProjects.empty();
            if (!canOpen) ImGui::BeginDisabled();
            if (EditorWidgets::AccentButton("Open Project", true, ImVec2(148.0f, 0.0f)) && canOpen && ctx.openProjectFn) {
                ctx.openProjectFn(localProjects[m_SelectedLocalProjectIdx].projectFilePath);
                if (insidePopup) ImGui::CloseCurrentPopup();
            }
            if (!canOpen) ImGui::EndDisabled();
            if (insidePopup) {
                ImGui::SameLine();
                if (ImGui::Button("Cancel", ImVec2(110.0f, 0.0f))) {
                    ImGui::CloseCurrentPopup();
                }
            }
        } else {
            const auto templates = ProjectManager::DiscoverTemplates();
            if (ImGui::BeginTable("TemplatesSplit", 2, ImGuiTableFlags_BordersInnerV)) {
                ImGui::TableSetupColumn("TemplateList", ImGuiTableColumnFlags_WidthFixed, 220.0f);
                ImGui::TableSetupColumn("TemplateDetail", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableNextRow();

                ImGui::TableSetColumnIndex(0);
                ImGui::BeginChild("TemplateListPane", ImVec2(0.0f, bodyH));
                if (m_SelectedTemplateIdx >= static_cast<int>(templates.size())) {
                    m_SelectedTemplateIdx = 0;
                }
                for (int i = 0; i < static_cast<int>(templates.size()); ++i) {
                    if (ImGui::Selectable(templates[i].name.c_str(), i == m_SelectedTemplateIdx, ImGuiSelectableFlags_NoAutoClosePopups)) {
                        m_SelectedTemplateIdx = i;
                    }
                }
                ImGui::EndChild();

                ImGui::TableSetColumnIndex(1);
                ImGui::BeginChild("TemplateDetailPane", ImVec2(0.0f, bodyH));
                if (!templates.empty()) {
                    const auto& tpl = templates[m_SelectedTemplateIdx];
                    ImGui::TextColored(pal.accentHover, "%s", tpl.name.c_str());
                    ImGui::Separator();
                    ImGui::Spacing();
                    ImGui::TextWrapped("%s", tpl.description.empty() ? "Starter project template." : tpl.description.c_str());
                    ImGui::Spacing();
                    ImGui::TextDisabled("Template Source: %s", tpl.templateDir.filename().string().c_str());
                    ImGui::TextDisabled("Target Folder: Projects/%s/", m_NewProjectName);
                }
                ImGui::EndChild();
                ImGui::EndTable();
            }

            ImGui::Separator();
            ImGui::Spacing();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Project Name");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(260.0f);
            const bool enterPressed = ImGui::InputText("##NewProjName", m_NewProjectName, sizeof(m_NewProjectName), ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::SameLine();

            const bool canCreate = !templates.empty() && m_NewProjectName[0] != '\0';
            if (!canCreate) ImGui::BeginDisabled();
            if (EditorWidgets::GreenAddButton("Create Project", ImVec2(148.0f, 0.0f)) || (canCreate && enterPressed)) {
                auto res = ProjectManager::CreateProjectFromTemplate(templates[m_SelectedTemplateIdx].templateDir, m_NewProjectName);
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
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);

        const ImGuiWindowFlags winFlags =
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings;

        if (ImGui::Begin("Rvelent Project Browser", nullptr, winFlags)) {
            const auto& pal = EditorTheme::GetPalette();
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24.0f, 18.0f));
            ImGui::TextColored(pal.accentHover, "RVELENT PROJECT BROWSER");
            ImGui::SameLine();
            ImGui::TextDisabled("  Select a project or start from a template");
            ImGui::Separator();
            ImGui::Spacing();
            DrawProjectBrowserBody(ctx, startupMode, false);
            ImGui::PopStyleVar();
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

        // 1. Unified Project Browser Modal
        ImGui::SetNextWindowSize(ImVec2(820.0f, 520.0f), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("Project Browser", nullptr, ImGuiWindowFlags_NoResize)) {
            DrawProjectBrowserBody(ctx, false, true);
            ImGui::EndPopup();
        }

        // 2. New Level Modal (Consistent flat card picker)
        ImGui::SetNextWindowSize(ImVec2(640.0f, 340.0f), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("New Level", nullptr, ImGuiWindowFlags_NoResize)) {
            struct LevelCardInfo {
                const char* title;
                const char* desc;
                ImVec4 accentCol;
            };
            const LevelCardInfo cards[] = {
                {"Empty Level",    "Clean blank scene with only a starting camera.",     pal.textMuted},
                {"Basic Lit",      "Starter directional light, sky, and ground plane.", pal.accentPrimary},
                {"Showcase Stage", "Lit ground plane with rotating sample meshes.",     pal.successBadge},
            };

            const float cardW = (ImGui::GetContentRegionAvail().x - 16.0f) / 3.0f;
            const float cardH = 132.0f;
            for (int i = 0; i < 3; ++i) {
                if (i > 0) ImGui::SameLine(0.0f, 8.0f);
                ImGui::PushID(i);
                const ImVec2 pos = ImGui::GetCursorScreenPos();
                const bool selected = (m_NewLevelTemplateIdx == i);
                if (ImGui::InvisibleButton("##LevelCard", ImVec2(cardW, cardH))) {
                    m_NewLevelTemplateIdx = i;
                }
                const bool hovered = ImGui::IsItemHovered();
                const bool dblClick = hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);

                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImVec2 pMax(pos.x + cardW, pos.y + cardH);
                const ImVec4 bgCol = selected ? pal.cardSelectedBg : (hovered ? pal.cardHover : pal.cardBg);
                const ImVec4 borderCol = selected ? pal.selectionBorder : pal.cardBorder;
                dl->AddRectFilled(pos, pMax, EditorTheme::ToCol32(bgCol), 4.0f);
                dl->AddRectFilled(pos, ImVec2(pMax.x, pos.y + 4.0f), EditorTheme::ToCol32(cards[i].accentCol), 4.0f, ImDrawFlags_RoundCornersTop);
                dl->AddRect(pos, pMax, EditorTheme::ToCol32(borderCol), 4.0f, 0, selected ? 1.5f : 1.0f);

                dl->AddText(ImVec2(pos.x + 12.0f, pos.y + 18.0f), EditorTheme::ToCol32(pal.textPrimary), cards[i].title);
                dl->PushClipRect(ImVec2(pos.x + 10.0f, pos.y + 44.0f), ImVec2(pMax.x - 10.0f, pMax.y - 10.0f), true);
                dl->AddText(nullptr, 0.0f, ImVec2(pos.x + 12.0f, pos.y + 48.0f), EditorTheme::ToCol32(pal.textMuted), cards[i].desc, nullptr, cardW - 22.0f);
                dl->PopClipRect();

                ImGui::PopID();

                if (dblClick && ctx.createLevelFn) {
                    ctx.createLevelFn(m_NewLevelName, static_cast<LevelTemplateKind>(i), {});
                    ImGui::CloseCurrentPopup();
                }
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Level Name");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(260.0f);
            const bool enterPressed = ImGui::InputText("##NewLevelName", m_NewLevelName, sizeof(m_NewLevelName), ImGuiInputTextFlags_EnterReturnsTrue);

            ImGui::Spacing();
            if ((EditorWidgets::GreenAddButton("Create", ImVec2(130.0f, 0.0f)) || enterPressed) && ctx.createLevelFn) {
                ctx.createLevelFn(m_NewLevelName, static_cast<LevelTemplateKind>(std::clamp(m_NewLevelTemplateIdx, 0, 2)), {});
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // 3. New Folder Modal
        if (ImGui::BeginPopupModal("New Folder", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Folder Name");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(240.0f);
            const bool enterPressed = ImGui::InputText("##NewFolderName", m_NewFolderName, sizeof(m_NewFolderName), ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::Spacing();

            if ((EditorWidgets::GreenAddButton("Create", ImVec2(120.0f, 0.0f)) || enterPressed) && ctx.createFolderFn) {
                ctx.createFolderFn(m_NewFolderName);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

}
