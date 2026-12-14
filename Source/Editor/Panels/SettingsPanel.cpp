#include "Editor/Panels/SettingsPanel.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <sstream>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Assets/AssetManager.h"
#include "Runtime/Engine/Project/Project.h"

namespace Rvelent {

    namespace {
        std::filesystem::path GetPrefsPath() {
            return VFS::GetEngineRoot() / "Config" / "EditorPreferences.json";
        }

        std::filesystem::path GetEngineCfgPath() {
            return VFS::GetEngineRoot() / "Config" / "EngineConfig.json";
        }

        std::string SerializeSettingsSnapshot(const EditorContext& ctx) {
            nlohmann::json j{
                {"cameraMoveSpeed", ctx.preferences.cameraMoveSpeed},
                {"cameraFastMultiplier", ctx.preferences.cameraFastMultiplier},
                {"mouseSensitivity", ctx.preferences.mouseSensitivity},
                {"showEngineContent", ctx.preferences.showEngineContent},
                {"showPluginContent", ctx.preferences.showPluginContent},
                {"lockLayout", ctx.preferences.lockLayout},
                {"defaultWindowWidth", ctx.engineConfig.defaultWindowWidth},
                {"defaultWindowHeight", ctx.engineConfig.defaultWindowHeight},
                {"defaultVSync", ctx.engineConfig.defaultVSync},
                {"workerThreadCount", ctx.engineConfig.workerThreadCount},
            };
            if (ProjectManager::HasActiveProject()) {
                const auto& proj = ProjectManager::GetActiveProject();
                j["projName"] = proj.name;
                j["projStartup"] = proj.startupLevel;
                j["projGM"] = proj.gameManagerClass;
                j["projDesc"] = proj.description;
            }
            return j.dump();
        }

        void ApplySettingsSnapshot(EditorContext& ctx, const std::string& jsonStr) {
            try {
                const auto j = nlohmann::json::parse(jsonStr);
                ctx.preferences.cameraMoveSpeed = j.value("cameraMoveSpeed", ctx.preferences.cameraMoveSpeed);
                ctx.preferences.cameraFastMultiplier = j.value("cameraFastMultiplier", ctx.preferences.cameraFastMultiplier);
                ctx.preferences.mouseSensitivity = j.value("mouseSensitivity", ctx.preferences.mouseSensitivity);
                ctx.preferences.showEngineContent = j.value("showEngineContent", ctx.preferences.showEngineContent);
                ctx.preferences.showPluginContent = j.value("showPluginContent", ctx.preferences.showPluginContent);
                ctx.preferences.lockLayout = j.value("lockLayout", ctx.preferences.lockLayout);
                ctx.engineConfig.defaultWindowWidth = j.value("defaultWindowWidth", ctx.engineConfig.defaultWindowWidth);
                ctx.engineConfig.defaultWindowHeight = j.value("defaultWindowHeight", ctx.engineConfig.defaultWindowHeight);
                ctx.engineConfig.defaultVSync = j.value("defaultVSync", ctx.engineConfig.defaultVSync);
                ctx.engineConfig.workerThreadCount = j.value("workerThreadCount", ctx.engineConfig.workerThreadCount);

                if (ProjectManager::HasActiveProject() && j.contains("projName")) {
                    auto& proj = ProjectManager::GetActiveProjectMutable();
                    proj.name = j.value("projName", proj.name);
                    proj.startupLevel = j.value("projStartup", proj.startupLevel);
                    proj.gameManagerClass = j.value("projGM", proj.gameManagerClass);
                    proj.description = j.value("projDesc", proj.description);
                }
            } catch (...) {}
        }
    }

    void SettingsPanel::LoadAllConfigs(EditorContext& ctx) {
        if (std::ifstream in(GetPrefsPath(), std::ios::binary); in) {
            try {
                std::ostringstream ss;
                ss << in.rdbuf();
                const auto j = nlohmann::json::parse(ss.str());
                ctx.preferences.cameraMoveSpeed = j.value("cameraMoveSpeed", ctx.preferences.cameraMoveSpeed);
                ctx.preferences.cameraFastMultiplier = j.value("cameraFastMultiplier", ctx.preferences.cameraFastMultiplier);
                ctx.preferences.mouseSensitivity = j.value("mouseSensitivity", ctx.preferences.mouseSensitivity);
                ctx.preferences.lockLayout = j.value("lockLayout", ctx.preferences.lockLayout);
                ctx.preferences.showPluginContent = j.value("showPluginContent", ctx.preferences.showPluginContent);
                ctx.preferences.showEngineContent = j.value("showEngineContent", ctx.preferences.showEngineContent);
            } catch (...) {}
        }

        if (std::ifstream in(GetEngineCfgPath(), std::ios::binary); in) {
            try {
                std::ostringstream ss;
                ss << in.rdbuf();
                const auto j = nlohmann::json::parse(ss.str());
                ctx.engineConfig.rendererBackend = j.value("rendererBackend", ctx.engineConfig.rendererBackend);
                ctx.engineConfig.defaultWindowWidth = j.value("defaultWindowWidth", ctx.engineConfig.defaultWindowWidth);
                ctx.engineConfig.defaultWindowHeight = j.value("defaultWindowHeight", ctx.engineConfig.defaultWindowHeight);
                ctx.engineConfig.defaultVSync = j.value("defaultVSync", ctx.engineConfig.defaultVSync);
                ctx.engineConfig.workerThreadCount = j.value("workerThreadCount", ctx.engineConfig.workerThreadCount);
            } catch (...) {}
        }
    }

    void SettingsPanel::SavePreferences(const EditorContext& ctx) {
        std::error_code ec;
        const auto path = GetPrefsPath();
        std::filesystem::create_directories(path.parent_path(), ec);

        nlohmann::json j{
            {"cameraMoveSpeed", ctx.preferences.cameraMoveSpeed},
            {"cameraFastMultiplier", ctx.preferences.cameraFastMultiplier},
            {"mouseSensitivity", ctx.preferences.mouseSensitivity},
            {"lockLayout", ctx.preferences.lockLayout},
            {"showPluginContent", ctx.preferences.showPluginContent},
            {"showEngineContent", ctx.preferences.showEngineContent},
        };
        if (std::ofstream out(path, std::ios::binary | std::ios::trunc); out) {
            out << j.dump(2);
            RV_INFO("Saved Editor Preferences to {}", path.string());
        }
    }

    void SettingsPanel::SaveEngineConfig(const EditorContext& ctx) {
        std::error_code ec;
        const auto path = GetEngineCfgPath();
        std::filesystem::create_directories(path.parent_path(), ec);

        nlohmann::json j{
            {"rendererBackend", ctx.engineConfig.rendererBackend},
            {"defaultWindowWidth", ctx.engineConfig.defaultWindowWidth},
            {"defaultWindowHeight", ctx.engineConfig.defaultWindowHeight},
            {"defaultVSync", ctx.engineConfig.defaultVSync},
            {"workerThreadCount", ctx.engineConfig.workerThreadCount},
        };
        if (std::ofstream out(path, std::ios::binary | std::ios::trunc); out) {
            out << j.dump(2);
            RV_INFO("Saved Engine Configuration to {} (restart required)", path.string());
        }
    }

    void SettingsPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open) {
            return;
        }

        const auto& pal = EditorTheme::GetPalette();

        if (ImGui::Begin("Settings", &m_Open)) {
            // Top segment tabs on left; Search + Undo + Save on right
            const char* segmentNames[] = {"Preferences", "Project", "Configuration [Restart]"};
            for (int i = 0; i < 3; ++i) {
                if (i > 0) ImGui::SameLine(0.0f, 6.0f);
                if (EditorWidgets::AccentButton(segmentNames[i], m_SegmentIdx == i, ImVec2(0.0f, 28.0f))) {
                    if (m_SegmentIdx != i) {
                        m_SegmentIdx = i;
                        m_SubCategoryIdx = 0;
                    }
                }
            }

            const float rightControlsW = 398.0f;
            ImGui::SameLine();
            const float rightX = ImGui::GetWindowContentRegionMax().x - rightControlsW;
            if (rightX > ImGui::GetCursorPosX() + 12.0f) {
                ImGui::SetCursorPosX(rightX);
            }
            ImGui::SetNextItemWidth(220.0f);
            ImGui::InputTextWithHint("##SettingsSearch", "Search settings...", m_Search, sizeof(m_Search));

            ImGui::SameLine();
            const bool canUndo = ctx.commandHistory.CanUndo();
            if (!canUndo) ImGui::BeginDisabled();
            if (ImGui::Button("Undo", ImVec2(64.0f, 28.0f)) && ctx.undoFn) {
                ctx.undoFn();
            }
            if (!canUndo) ImGui::EndDisabled();

            ImGui::SameLine();
            if (EditorWidgets::GreenAddButton("Save", ImVec2(96.0f, 28.0f))) {
                if (m_SegmentIdx == 0) {
                    SavePreferences(ctx);
                } else if (m_SegmentIdx == 1) {
                    if (ProjectManager::HasActiveProject()) {
                        if (auto res = ProjectManager::SaveActiveProject(); !res) {
                            RV_ERROR("Failed to save project settings: {}", res.error().message);
                        }
                    }
                } else {
                    ctx.restartRequired = true;
                    SaveEngineConfig(ctx);
                }
            }

            ImGui::Separator();

            if (ctx.restartRequired) {
                ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.warningBg);
                ImGui::BeginChild("RestartBanner", ImVec2(0.0f, 32.0f), true);
                ImGui::TextColored(pal.warningText,
                                   "Configuration changes saved to Config/EngineConfig.json require restarting Rvelent to take effect.");
                ImGui::EndChild();
                ImGui::PopStyleColor();
                ImGui::Spacing();
            }

            auto matchesFilter = [&](const char* label) -> bool {
                return m_Search[0] == '\0' || EditorTheme::ContainsCaseInsensitive(label, m_Search);
            };

            static std::string s_SettingsBaseline;
            auto recordDiscreteUndo = [&](const char* actionLabel, const std::string& before) {
                const std::string after = SerializeSettingsSnapshot(ctx);
                if (before != after) {
                    ctx.commandHistory.Push(EditorUndoEntry{
                        .label = actionLabel,
                        .beforeState = before,
                        .afterState = after,
                        .applyState = [&ctx](const std::string& s) { ApplySettingsSnapshot(ctx, s); }
                    });
                }
            };
            auto captureActivate = [&]() {
                if (ImGui::IsItemActivated()) {
                    s_SettingsBaseline = SerializeSettingsSnapshot(ctx);
                }
            };
            auto commitDeactivate = [&](const char* actionLabel) {
                if (ImGui::IsItemDeactivatedAfterEdit() && !s_SettingsBaseline.empty()) {
                    recordDiscreteUndo(actionLabel, s_SettingsBaseline);
                    s_SettingsBaseline.clear();
                }
            };

            if (ImGui::BeginTable("SettingsSplit", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
                ImGui::TableSetupColumn("Categories", ImGuiTableColumnFlags_WidthFixed, 210.0f);
                ImGui::TableSetupColumn("Properties", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableNextRow();

                // Left grouped Category Sidebar with Section Titles
                ImGui::TableSetColumnIndex(0);
                ImGui::BeginChild("SettingsCategories", ImVec2(0.0f, 0.0f));
                if (ImGui::Selectable("All Sections", m_SubCategoryIdx == 0)) {
                    m_SubCategoryIdx = 0;
                }
                ImGui::Spacing();

                auto drawSidebarGroup = [&](const char* groupTitle, const char* const* items, const int* ids, int count) {
                    ImGui::Separator();
                    ImGui::TextDisabled("%s", groupTitle);
                    for (int i = 0; i < count; ++i) {
                        ImGui::Indent(8.0f);
                        if (ImGui::Selectable(items[i], m_SubCategoryIdx == ids[i])) {
                            m_SubCategoryIdx = ids[i];
                        }
                        ImGui::Unindent(8.0f);
                    }
                    ImGui::Spacing();
                };

                if (m_SegmentIdx == 0) {
                    const char* lvlItems[] = {"Viewport & Camera"};
                    const int lvlIds[] = {1};
                    drawSidebarGroup("LEVEL EDITOR", lvlItems, lvlIds, 1);

                    const char* ctItems[] = {"Content Browser"};
                    const int ctIds[] = {2};
                    drawSidebarGroup("CONTENT", ctItems, ctIds, 1);

                    const char* uiItems[] = {"Editor Layout"};
                    const int uiIds[] = {3};
                    drawSidebarGroup("APPEARANCE", uiItems, uiIds, 1);
                } else if (m_SegmentIdx == 1) {
                    const char* genItems[] = {"Project Metadata"};
                    const int genIds[] = {1};
                    drawSidebarGroup("PROJECT", genItems, genIds, 1);

                    const char* gmItems[] = {"Maps & Modes"};
                    const int gmIds[] = {2};
                    drawSidebarGroup("GAMEPLAY", gmItems, gmIds, 1);
                } else {
                    const char* winItems[] = {"Window & Display"};
                    const int winIds[] = {1};
                    drawSidebarGroup("DISPLAY", winItems, winIds, 1);

                    const char* engItems[] = {"Engine & Threading"};
                    const int engIds[] = {2};
                    drawSidebarGroup("SYSTEM", engItems, engIds, 1);
                }
                ImGui::EndChild();

                // Right Sectioned Property Area
                ImGui::TableSetColumnIndex(1);
                ImGui::BeginChild("SettingsBody", ImVec2(0.0f, 0.0f));

                if (m_SegmentIdx == 0) {
                    if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 1) {
                        if (EditorWidgets::BeginSection("Viewport & Camera", true)) {
                            if (EditorWidgets::BeginPropertyTable("PrefCamTable", 220.0f)) {
                                if (matchesFilter("Camera Move Speed")) {
                                    EditorWidgets::PropertyLabel("Camera Move Speed");
                                    ImGui::DragFloat("##CamSpeed", &ctx.preferences.cameraMoveSpeed, 0.1f, 0.5f, 50.0f, "%.2f");
                                    captureActivate();
                                    commitDeactivate("Edit Camera Move Speed");
                                }
                                if (matchesFilter("Fast Shift Multiplier")) {
                                    EditorWidgets::PropertyLabel("Fast Shift Multiplier");
                                    ImGui::DragFloat("##FastMult", &ctx.preferences.cameraFastMultiplier, 0.1f, 1.0f, 10.0f, "%.2f");
                                    captureActivate();
                                    commitDeactivate("Edit Fast Shift Multiplier");
                                }
                                if (matchesFilter("Mouse Look Sensitivity")) {
                                    EditorWidgets::PropertyLabel("Mouse Look Sensitivity");
                                    ImGui::DragFloat("##MouseSens", &ctx.preferences.mouseSensitivity, 0.01f, 0.02f, 1.5f, "%.3f");
                                    captureActivate();
                                    commitDeactivate("Edit Mouse Sensitivity");
                                }
                                EditorWidgets::EndPropertyTable();
                            }
                        }
                    }

                    if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 2) {
                        if (EditorWidgets::BeginSection("Content Browser", true)) {
                            if (EditorWidgets::BeginPropertyTable("PrefContentTable", 220.0f)) {
                                if (matchesFilter("Show Engine Content")) {
                                    EditorWidgets::PropertyLabel("Show Engine Content");
                                    const std::string before = SerializeSettingsSnapshot(ctx);
                                    if (ImGui::Checkbox("##ShowEngineContent", &ctx.preferences.showEngineContent)) {
                                        recordDiscreteUndo("Toggle Show Engine Content", before);
                                    }
                                }
                                if (matchesFilter("Show Plugin Content")) {
                                    EditorWidgets::PropertyLabel("Show Plugin Content");
                                    const std::string before = SerializeSettingsSnapshot(ctx);
                                    if (ImGui::Checkbox("##ShowPluginContent", &ctx.preferences.showPluginContent)) {
                                        recordDiscreteUndo("Toggle Show Plugin Content", before);
                                    }
                                }
                                EditorWidgets::EndPropertyTable();
                            }
                        }
                    }

                    if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 3) {
                        if (EditorWidgets::BeginSection("Editor Layout", true)) {
                            if (EditorWidgets::BeginPropertyTable("PrefLayoutTable", 220.0f)) {
                                if (matchesFilter("Lock Dock Layout")) {
                                    EditorWidgets::PropertyLabel("Lock Dock Layout");
                                    const std::string before = SerializeSettingsSnapshot(ctx);
                                    if (ImGui::Checkbox("##LockDockLayout", &ctx.preferences.lockLayout)) {
                                        recordDiscreteUndo("Toggle Lock Layout", before);
                                    }
                                }
                                EditorWidgets::EndPropertyTable();
                            }
                        }
                    }
                } else if (m_SegmentIdx == 1) {
                    if (!ProjectManager::HasActiveProject()) {
                        ImGui::TextDisabled("No active project loaded.");
                    } else {
                        auto& proj = ProjectManager::GetActiveProjectMutable();

                        if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 1) {
                            if (EditorWidgets::BeginSection("Project Metadata", true)) {
                                if (EditorWidgets::BeginPropertyTable("ProjGeneralTable", 220.0f)) {
                                    if (matchesFilter("Project Name")) {
                                        EditorWidgets::PropertyLabel("Project Name");
                                        char nameBuf[128]{};
                                        std::snprintf(nameBuf, sizeof(nameBuf), "%s", proj.name.c_str());
                                        if (ImGui::InputText("##ProjName", nameBuf, sizeof(nameBuf))) {
                                            proj.name = nameBuf;
                                        }
                                        captureActivate();
                                        commitDeactivate("Edit Project Name");
                                    }
                                    if (matchesFilter("Description")) {
                                        EditorWidgets::PropertyLabel("Description");
                                        char descBuf[256]{};
                                        std::snprintf(descBuf, sizeof(descBuf), "%s", proj.description.c_str());
                                        if (ImGui::InputText("##ProjDesc", descBuf, sizeof(descBuf))) {
                                            proj.description = descBuf;
                                        }
                                        captureActivate();
                                        commitDeactivate("Edit Project Description");
                                    }
                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }

                        if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 2) {
                            if (EditorWidgets::BeginSection("Maps & Modes", true)) {
                                if (EditorWidgets::BeginPropertyTable("ProjMapsTable", 220.0f)) {
                                    if (matchesFilter("Startup Level")) {
                                        std::vector<EditorWidgets::PickerOption> levelOpts;
                                        for (const auto& asset : AssetManager::GetAllAssets()) {
                                            if (asset.type == AssetType::Level) {
                                                levelOpts.push_back(EditorWidgets::PickerOption{
                                                    .value = asset.virtualPath,
                                                    .label = asset.physicalPath.stem().string(),
                                                    .subtitle = asset.virtualPath
                                                });
                                            }
                                        }
                                        EditorWidgets::PropertyLabel("Startup Level");
                                        const std::string before = SerializeSettingsSnapshot(ctx);
                                        if (EditorWidgets::SearchablePickerCombo(
                                                "##StartupLevelPicker",
                                                proj.startupLevel,
                                                levelOpts,
                                                "Select Level...",
                                                "+ New Level",
                                                [&ctx]() { ctx.openNewLevelModal = true; })) {
                                            recordDiscreteUndo("Change Startup Level", before);
                                        }
                                    }

                                    if (matchesFilter("GameManager")) {
                                        std::vector<EditorWidgets::PickerOption> gmOpts{
                                            {"DefaultGameManager", "DefaultGameManager", "Built-in persistent game manager"},
                                            {"SandboxGameManager", "SandboxGameManager", "Minimal sandbox game state"},
                                        };
                                        if (!proj.gameManagerClass.empty() &&
                                            std::none_of(gmOpts.begin(), gmOpts.end(), [&](const auto& o) { return o.value == proj.gameManagerClass; })) {
                                            gmOpts.push_back({proj.gameManagerClass, proj.gameManagerClass, "Custom Project Class"});
                                        }
                                        EditorWidgets::PropertyLabel("GameManager");
                                        const std::string before = SerializeSettingsSnapshot(ctx);
                                        bool openNewGmPopup = false;
                                        if (EditorWidgets::SearchablePickerCombo(
                                                "##GameManagerPicker",
                                                proj.gameManagerClass,
                                                gmOpts,
                                                "Select GameManager...",
                                                "+ Custom",
                                                [&openNewGmPopup]() { openNewGmPopup = true; })) {
                                            recordDiscreteUndo("Change GameManager", before);
                                        }
                                        if (openNewGmPopup) {
                                            ImGui::OpenPopup("NewGameManagerPopup");
                                        }

                                        if (ImGui::BeginPopup("NewGameManagerPopup")) {
                                            static char s_NewGmClass[128] = "CustomGameManager";
                                            ImGui::TextDisabled("New GameManager Class");
                                            ImGui::SetNextItemWidth(220.0f);
                                            const bool enter = ImGui::InputText("##NewGMInput", s_NewGmClass, sizeof(s_NewGmClass), ImGuiInputTextFlags_EnterReturnsTrue);
                                            if ((EditorWidgets::GreenAddButton("Apply") || enter) && s_NewGmClass[0] != '\0') {
                                                const std::string gmBefore = SerializeSettingsSnapshot(ctx);
                                                proj.gameManagerClass = s_NewGmClass;
                                                recordDiscreteUndo("Set Custom GameManager", gmBefore);
                                                ImGui::CloseCurrentPopup();
                                            }
                                            ImGui::EndPopup();
                                        }
                                    }
                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }
                    }
                } else {
                    bool changed = false;
                    if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 1) {
                        if (EditorWidgets::BeginSection("Window & Display", true)) {
                            if (EditorWidgets::BeginPropertyTable("CfgDisplayTable", 220.0f)) {
                                if (matchesFilter("Default Window Width")) {
                                    EditorWidgets::PropertyLabel("Default Window Width");
                                    int width = static_cast<int>(ctx.engineConfig.defaultWindowWidth);
                                    if (ImGui::DragInt("##WinW", &width, 8, 640, 3840)) {
                                        ctx.engineConfig.defaultWindowWidth = static_cast<uint32_t>(width);
                                        changed = true;
                                    }
                                    captureActivate();
                                    commitDeactivate("Edit Default Width");
                                }
                                if (matchesFilter("Default Window Height")) {
                                    EditorWidgets::PropertyLabel("Default Window Height");
                                    int height = static_cast<int>(ctx.engineConfig.defaultWindowHeight);
                                    if (ImGui::DragInt("##WinH", &height, 8, 480, 2160)) {
                                        ctx.engineConfig.defaultWindowHeight = static_cast<uint32_t>(height);
                                        changed = true;
                                    }
                                    captureActivate();
                                    commitDeactivate("Edit Default Height");
                                }
                                if (matchesFilter("Default VSync")) {
                                    EditorWidgets::PropertyLabel("Default VSync");
                                    const std::string before = SerializeSettingsSnapshot(ctx);
                                    if (ImGui::Checkbox("##DefaultVSync", &ctx.engineConfig.defaultVSync)) {
                                        changed = true;
                                        recordDiscreteUndo("Toggle VSync", before);
                                    }
                                }
                                EditorWidgets::EndPropertyTable();
                            }
                        }
                    }

                    if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 2) {
                        if (EditorWidgets::BeginSection("Engine & Threading", true)) {
                            if (EditorWidgets::BeginPropertyTable("CfgSystemTable", 220.0f)) {
                                if (matchesFilter("Renderer Backend")) {
                                    EditorWidgets::PropertyLabel("Renderer Backend");
                                    ImGui::BeginDisabled();
                                    char backendBuf[64]{};
                                    std::snprintf(backendBuf, sizeof(backendBuf), "%s", ctx.engineConfig.rendererBackend.c_str());
                                    ImGui::InputText("##RendererBackend", backendBuf, sizeof(backendBuf), ImGuiInputTextFlags_ReadOnly);
                                    ImGui::EndDisabled();
                                }
                                if (matchesFilter("Worker Threads (0 = Auto)")) {
                                    EditorWidgets::PropertyLabel("Worker Threads (0 = Auto)");
                                    if (ImGui::DragInt("##WorkerThreads", &ctx.engineConfig.workerThreadCount, 1, 0, 64)) {
                                        changed = true;
                                    }
                                    captureActivate();
                                    commitDeactivate("Edit Worker Threads");
                                }
                                EditorWidgets::EndPropertyTable();
                            }
                        }
                    }

                    if (changed) {
                        ctx.restartRequired = true;
                    }
                }

                ImGui::EndChild();
                ImGui::EndTable();
            }
        }
        ImGui::End();
    }

}
