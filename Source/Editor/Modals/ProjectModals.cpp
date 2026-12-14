#include "Editor/Modals/ProjectModals.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Project/Project.h"

namespace Rvelent {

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
            ImGui::Text("Level Name:");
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
            ImGui::Text("Create Folder inside current directory:");
            ImGui::SetNextItemWidth(300.0f);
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
            ImGui::Text("Project Name:");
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

        // 4. Open Existing Local Project
        ImGui::SetNextWindowSize(ImVec2(600.0f, 360.0f), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("Open Project", nullptr, ImGuiWindowFlags_NoResize)) {
            const auto localProjects = ProjectManager::DiscoverLocalProjects();
            ImGui::Text("Local Projects (Projects/):");
            ImGui::BeginChild("LocalProjectsList", ImVec2(0.0f, 180.0f), true);
            if (localProjects.empty()) {
                ImGui::TextDisabled("No local projects yet. Use File -> New Project...");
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
                        std::snprintf(m_OpenProjectPathBuf, sizeof(m_OpenProjectPathBuf), "%s", proj.projectFilePath.string().c_str());
                        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && ctx.openProjectFn) {
                            ctx.openProjectFn(proj.projectFilePath);
                            ImGui::CloseCurrentPopup();
                        }
                    }
                }
            }
            ImGui::EndChild();

            ImGui::Spacing();
            ImGui::Text("Project File (.rproj):");
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputTextWithHint("##RprojPath", "C:/path/to/MyProject.rproj", m_OpenProjectPathBuf, sizeof(m_OpenProjectPathBuf));
            ImGui::Spacing();

            if (ImGui::Button("Open", ImVec2(130.0f, 0.0f)) && ctx.openProjectFn) {
                if (m_OpenProjectPathBuf[0] != '\0') {
                    ctx.openProjectFn(m_OpenProjectPathBuf);
                    ImGui::CloseCurrentPopup();
                } else if (!localProjects.empty()) {
                    ctx.openProjectFn(localProjects[m_SelectedLocalProjectIdx].projectFilePath);
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(130.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

}
