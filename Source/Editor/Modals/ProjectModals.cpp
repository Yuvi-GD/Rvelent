#include "Editor/Modals/ProjectModals.h"

#include <algorithm>
#include <filesystem>
#include <imgui.h>
#include <SDL3/SDL.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorWidgets.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Project/Project.h"

namespace Rvelent {

    void ProjectModals::DrawStartupProjectBrowser(EditorContext& ctx) {
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);

        const ImGuiWindowFlags winFlags =
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings;

        if (ImGui::Begin("Rvelent Project Browser", nullptr, winFlags)) {
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            const float boxW = std::min(880.0f, avail.x - 48.0f);
            const float boxH = std::min(560.0f, avail.y - 48.0f);
            ImGui::SetCursorPos(ImVec2((avail.x - boxW) * 0.5f, (avail.y - boxH) * 0.5f));

            ImGui::BeginChild("ProjectLauncherCard", ImVec2(boxW, boxH), true);

            // Header + Top Segment Bar
            ImGui::TextColored(ImVec4(0.35f, 0.72f, 1.0f, 1.0f), "RVELENT PROJECT BROWSER");
            ImGui::SameLine();
            ImGui::TextDisabled("  Select an existing project or create one from a template");
            ImGui::Separator();
            ImGui::Spacing();

            auto drawSegmentBtn = [&](const char* label, int idx) {
                const bool active = (m_StartupTabIdx == idx);
                if (active) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.50f, 0.88f, 1.0f));
                }
                if (ImGui::Button(label, ImVec2(140.0f, 30.0f))) {
                    m_StartupTabIdx = idx;
                }
                if (active) {
                    ImGui::PopStyleColor();
                }
            };
            drawSegmentBtn("Projects", 0);
            ImGui::SameLine(0.0f, 8.0f);
            drawSegmentBtn("Templates", 1);

            ImGui::SameLine();
            const float exitX = ImGui::GetWindowContentRegionMax().x - 224.0f;
            if (exitX > ImGui::GetCursorPosX() + 12.0f) {
                ImGui::SetCursorPosX(exitX);
            }
            if (ImGui::Button("Browse .rproj...", ImVec2(130.0f, 30.0f)) && ctx.browseProjectDialogFn) {
                ctx.browseProjectDialogFn();
            }
            ImGui::SameLine();
            if (ImGui::Button("Exit", ImVec2(80.0f, 30.0f))) {
                SDL_Event quitEvent{};
                quitEvent.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&quitEvent);
            }

            ImGui::Spacing();
            ImGui::Separator();

            const float bodyH = ImGui::GetContentRegionAvail().y - 60.0f;

            if (m_StartupTabIdx == 0) {
                const auto localProjects = ProjectManager::DiscoverLocalProjects();
                ImGui::BeginChild("LauncherProjectsBody", ImVec2(0.0f, bodyH));
                if (localProjects.empty()) {
                    ImGui::Spacing();
                    ImGui::TextDisabled("No projects found in Projects/. Switch to 'Templates' to create your first project, or click 'Browse .rproj...'.");
                } else {
                    if (m_SelectedLocalProjectIdx >= static_cast<int>(localProjects.size())) {
                        m_SelectedLocalProjectIdx = 0;
                    }
                    constexpr float cardW = 240.0f;
                    constexpr float cardH = 110.0f;
                    const int cols = std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x / (cardW + 12.0f)));
                    for (int i = 0; i < static_cast<int>(localProjects.size()); ++i) {
                        if (i % cols != 0) ImGui::SameLine(0.0f, 12.0f);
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
                        }
                        ImDrawList* dl = ImGui::GetWindowDrawList();
                        const ImVec2 pMax(pos.x + cardW, pos.y + cardH);
                        dl->AddRectFilled(pos, pMax, sel ? IM_COL32(34, 58, 92, 255) : (hovered ? IM_COL32(42, 46, 54, 255) : IM_COL32(28, 30, 35, 255)), 5.0f);
                        dl->AddRectFilled(pos, ImVec2(pMax.x, pos.y + 4.0f), IM_COL32(56, 162, 250, 255), 5.0f, ImDrawFlags_RoundCornersTop);
                        dl->AddRect(pos, pMax, sel ? IM_COL32(46, 146, 248, 255) : IM_COL32(55, 58, 66, 255), 5.0f, 0, sel ? 2.0f : 1.0f);
                        dl->AddText(ImVec2(pos.x + 12.0f, pos.y + 16.0f), IM_COL32(236, 240, 246, 255), proj.name.c_str());
                        dl->AddText(ImVec2(pos.x + 12.0f, pos.y + 42.0f), IM_COL32(150, 158, 172, 255), proj.projectDir.filename().string().c_str());
                        dl->AddText(ImVec2(pos.x + 12.0f, pos.y + 68.0f), IM_COL32(118, 126, 140, 255), proj.startupLevel.c_str());
                        ImGui::PopID();
                    }
                }
                ImGui::EndChild();

                ImGui::Separator();
                ImGui::Spacing();
                const bool canOpen = !localProjects.empty();
                if (!canOpen) ImGui::BeginDisabled();
                if (ImGui::Button("Open Project", ImVec2(160.0f, 32.0f)) && canOpen && ctx.openProjectFn) {
                    ctx.openProjectFn(localProjects[m_SelectedLocalProjectIdx].projectFilePath);
                }
                if (!canOpen) ImGui::EndDisabled();
            } else {
                const auto templates = ProjectManager::DiscoverTemplates();
                if (ImGui::BeginTable("LauncherTplSplit", 2, ImGuiTableFlags_BordersInnerV)) {
                    ImGui::TableSetupColumn("List", ImGuiTableColumnFlags_WidthFixed, 220.0f);
                    ImGui::TableSetupColumn("Detail", ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableNextRow();

                    ImGui::TableSetColumnIndex(0);
                    ImGui::BeginChild("LauncherTplList", ImVec2(0.0f, bodyH));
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
                    ImGui::BeginChild("LauncherTplDetail", ImVec2(0.0f, bodyH));
                    if (!templates.empty()) {
                        const auto& tpl = templates[m_SelectedTemplateIdx];
                        ImGui::TextColored(ImVec4(0.35f, 0.72f, 1.0f, 1.0f), "%s", tpl.name.c_str());
                        ImGui::Separator();
                        ImGui::Spacing();
                        ImGui::TextWrapped("%s", tpl.description.empty() ? "Starter project template." : tpl.description.c_str());
                        ImGui::Spacing();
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
                const bool enterPressed = ImGui::InputText("##StartupNewProjName", m_NewProjectName, sizeof(m_NewProjectName), ImGuiInputTextFlags_EnterReturnsTrue);
                ImGui::SameLine();
                const bool canCreate = !templates.empty() && m_NewProjectName[0] != '\0';
                if (!canCreate) ImGui::BeginDisabled();
                if (EditorWidgets::GreenAddButton("Create Project", ImVec2(150.0f, 0.0f)) || (canCreate && enterPressed)) {
                    auto res = ProjectManager::CreateProjectFromTemplate(templates[m_SelectedTemplateIdx].templateDir, m_NewProjectName);
                    if (res && ctx.openProjectFn) {
                        ctx.openProjectFn(res->projectFilePath);
                    } else if (!res) {
                        RV_ERROR("Project creation failed: {}", res.error().message);
                    }
                }
                if (!canCreate) ImGui::EndDisabled();
            }

            ImGui::EndChild();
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
        if (ctx.openNewProjectModal) {
            ImGui::OpenPopup("Project Browser - New Project");
            ctx.openNewProjectModal = false;
        }
        if (ctx.openProjectModal) {
            ImGui::OpenPopup("Open Project");
            ctx.openProjectModal = false;
        }

        // 1. New Level (Card-based Template Picker)
        ImGui::SetNextWindowSize(ImVec2(640.0f, 340.0f), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("New Level", nullptr, ImGuiWindowFlags_NoResize)) {
            ImGui::Text("Select a Level Template:");
            ImGui::Spacing();

            struct LevelCardInfo {
                const char* title;
                const char* desc;
                ImU32 accentCol;
            };
            const LevelCardInfo cards[] = {
                {"Empty Level",    "Clean blank scene with only a starting camera.",     IM_COL32(130, 142, 162, 255)},
                {"Basic Lit",      "Starter directional light, sky, and ground plane.", IM_COL32(56, 162, 250, 255)},
                {"Showcase Stage", "Lit ground plane with rotating sample meshes.",     IM_COL32(72, 198, 162, 255)},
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
                const ImU32 bgCol = selected ? IM_COL32(34, 58, 92, 255)
                                  : (hovered ? IM_COL32(42, 46, 54, 255) : IM_COL32(28, 30, 35, 255));
                const ImU32 borderCol = selected ? IM_COL32(46, 146, 248, 255) : IM_COL32(55, 58, 66, 255);
                dl->AddRectFilled(pos, pMax, bgCol, 5.0f);
                dl->AddRectFilled(pos, ImVec2(pMax.x, pos.y + 5.0f), cards[i].accentCol, 5.0f, ImDrawFlags_RoundCornersTop);
                dl->AddRect(pos, pMax, borderCol, 5.0f, 0, selected ? 2.0f : 1.0f);

                dl->AddText(ImVec2(pos.x + 12.0f, pos.y + 18.0f), IM_COL32(236, 240, 246, 255), cards[i].title);
                dl->PushClipRect(ImVec2(pos.x + 10.0f, pos.y + 44.0f), ImVec2(pMax.x - 10.0f, pMax.y - 10.0f), true);
                dl->AddText(nullptr, 0.0f, ImVec2(pos.x + 12.0f, pos.y + 48.0f), IM_COL32(168, 174, 188, 255), cards[i].desc, nullptr, cardW - 22.0f);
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
            if ((ImGui::Button("Create", ImVec2(130.0f, 0.0f)) || enterPressed) && ctx.createLevelFn) {
                ctx.createLevelFn(m_NewLevelName, static_cast<LevelTemplateKind>(std::clamp(m_NewLevelTemplateIdx, 0, 2)), {});
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(130.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // 2. New Folder
        if (ImGui::BeginPopupModal("New Folder", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Folder Name");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(240.0f);
            const bool enterPressed = ImGui::InputText("##NewFolderName", m_NewFolderName, sizeof(m_NewFolderName), ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::Spacing();

            if ((ImGui::Button("Create", ImVec2(120.0f, 0.0f)) || enterPressed) && ctx.createFolderFn) {
                ctx.createFolderFn(m_NewFolderName);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // 3. New Project from Template
        ImGui::SetNextWindowSize(ImVec2(720.0f, 430.0f), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("Project Browser - New Project", nullptr, ImGuiWindowFlags_NoResize)) {
            const auto templates = ProjectManager::DiscoverTemplates();
            const float footerH = 74.0f;
            const float bodyH = ImGui::GetContentRegionAvail().y - footerH;

            if (ImGui::BeginTable("NewProjLayout", 2, ImGuiTableFlags_BordersInnerV)) {
                ImGui::TableSetupColumn("TemplateList", ImGuiTableColumnFlags_WidthFixed, 220.0f);
                ImGui::TableSetupColumn("TemplateDetails", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableNextRow();

                ImGui::TableSetColumnIndex(0);
                ImGui::BeginChild("TemplateListPane", ImVec2(0.0f, bodyH));
                ImGui::TextDisabled("TEMPLATES");
                ImGui::Separator();
                if (templates.empty()) {
                    ImGui::TextDisabled("No templates in Templates/");
                } else {
                    if (m_SelectedTemplateIdx >= static_cast<int>(templates.size())) {
                        m_SelectedTemplateIdx = 0;
                    }
                    for (int i = 0; i < static_cast<int>(templates.size()); ++i) {
                        const bool sel = (i == m_SelectedTemplateIdx);
                        if (ImGui::Selectable(templates[i].name.c_str(), sel, ImGuiSelectableFlags_NoAutoClosePopups)) {
                            m_SelectedTemplateIdx = i;
                        }
                    }
                }
                ImGui::EndChild();

                ImGui::TableSetColumnIndex(1);
                ImGui::BeginChild("TemplateDetailPane", ImVec2(0.0f, bodyH));
                if (!templates.empty()) {
                    const auto& tpl = templates[m_SelectedTemplateIdx];
                    ImGui::TextColored(ImVec4(0.35f, 0.72f, 1.0f, 1.0f), "%s", tpl.name.c_str());
                    ImGui::Separator();
                    ImGui::Spacing();
                    ImGui::TextWrapped("%s", tpl.description.empty() ? "Standard starter project template." : tpl.description.c_str());
                    ImGui::Spacing();
                    ImGui::TextDisabled("Template Source: %s", tpl.templateDir.filename().string().c_str());
                    ImGui::TextDisabled("Target Location: Projects/%s/", m_NewProjectName);
                }
                ImGui::EndChild();
                ImGui::EndTable();
            }

            ImGui::Separator();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Project Name");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(260.0f);
            const bool enterPressed = ImGui::InputText("##NewProjectName", m_NewProjectName, sizeof(m_NewProjectName), ImGuiInputTextFlags_EnterReturnsTrue);

            ImGui::SameLine();
            const bool canCreate = !templates.empty() && m_NewProjectName[0] != '\0';
            if (!canCreate) ImGui::BeginDisabled();
            if (ImGui::Button("Create", ImVec2(120.0f, 0.0f)) || (canCreate && enterPressed)) {
                auto res = ProjectManager::CreateProjectFromTemplate(templates[m_SelectedTemplateIdx].templateDir, m_NewProjectName);
                if (res) {
                    ctx.contentActiveRoot = VFS::GetProjectContentRoot();
                    ctx.contentCurrentDir = ctx.contentActiveRoot;
                    ctx.preferences.showEngineContent = false;
                    const auto startupPath = VFS::Resolve(res->startupLevel);
                    if (std::filesystem::exists(startupPath) && ctx.openLevelFn) {
                        ctx.openLevelFn(startupPath);
                    }
                    ImGui::CloseCurrentPopup();
                } else {
                    RV_ERROR("Project creation failed: {}", res.error().message);
                }
            }
            if (!canCreate) ImGui::EndDisabled();

            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // 4. Open Existing Project (using native Browse .rproj OS dialog — no path pasting required!)
        ImGui::SetNextWindowSize(ImVec2(560.0f, 320.0f), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("Open Project", nullptr, ImGuiWindowFlags_NoResize)) {
            const auto localProjects = ProjectManager::DiscoverLocalProjects();
            ImGui::Text("Local Projects (Projects/):");
            ImGui::BeginChild("LocalProjectsList", ImVec2(0.0f, 200.0f), true);
            if (localProjects.empty()) {
                ImGui::TextDisabled("No local projects yet. Use File -> New Project... or Browse .rproj...");
            } else {
                if (m_SelectedLocalProjectIdx >= static_cast<int>(localProjects.size())) {
                    m_SelectedLocalProjectIdx = 0;
                }
                for (int i = 0; i < static_cast<int>(localProjects.size()); ++i) {
                    const auto& proj = localProjects[i];
                    const bool sel = (i == m_SelectedLocalProjectIdx);
                    if (ImGui::Selectable((proj.name + "   [" + proj.projectDir.filename().string() + "]").c_str(),
                                          sel, ImGuiSelectableFlags_NoAutoClosePopups | ImGuiSelectableFlags_AllowDoubleClick)) {
                        m_SelectedLocalProjectIdx = i;
                        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && ctx.openProjectFn) {
                            ctx.openProjectFn(proj.projectFilePath);
                            ImGui::CloseCurrentPopup();
                        }
                    }
                }
            }
            ImGui::EndChild();

            ImGui::Spacing();
            const bool hasSel = !localProjects.empty();
            if (!hasSel) ImGui::BeginDisabled();
            if (ImGui::Button("Open Selected", ImVec2(130.0f, 0.0f)) && hasSel && ctx.openProjectFn) {
                ctx.openProjectFn(localProjects[m_SelectedLocalProjectIdx].projectFilePath);
                ImGui::CloseCurrentPopup();
            }
            if (!hasSel) ImGui::EndDisabled();

            ImGui::SameLine();
            if (ImGui::Button("Browse .rproj...", ImVec2(140.0f, 0.0f)) && ctx.browseProjectDialogFn) {
                ctx.browseProjectDialogFn();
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
