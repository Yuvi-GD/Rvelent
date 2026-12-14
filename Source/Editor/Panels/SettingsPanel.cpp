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
#include "Runtime/Engine/Project/Project.h"

namespace Rvelent {

    namespace {
        std::filesystem::path GetPrefsPath() {
            return VFS::GetEngineRoot() / "Config" / "EditorPreferences.json";
        }

        std::filesystem::path GetEngineCfgPath() {
            return VFS::GetEngineRoot() / "Config" / "EngineConfig.json";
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

        if (ImGui::Begin("Settings", &m_Open)) {
            // Top horizontal segment bar + Search filter
            const char* segmentNames[] = {"Preferences", "Project", "Configuration [Restart]"};
            for (int i = 0; i < 3; ++i) {
                if (i > 0) {
                    ImGui::SameLine(0.0f, 6.0f);
                }
                const bool active = (m_SegmentIdx == i);
                if (active) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.48f, 0.84f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.56f, 0.92f, 1.0f));
                }
                if (ImGui::Button(segmentNames[i], ImVec2(0.0f, 28.0f))) {
                    if (m_SegmentIdx != i) {
                        m_SegmentIdx = i;
                        m_SubCategoryIdx = 0;
                    }
                }
                if (active) {
                    ImGui::PopStyleColor(2);
                }
            }

            ImGui::SameLine();
            const float searchW = 240.0f;
            const float rightX = ImGui::GetWindowContentRegionMax().x - searchW;
            if (rightX > ImGui::GetCursorPosX() + 12.0f) {
                ImGui::SetCursorPosX(rightX);
            }
            ImGui::SetNextItemWidth(searchW);
            ImGui::InputTextWithHint("##SettingsSearch", "Search settings...", m_Search, sizeof(m_Search));
            ImGui::Separator();

            if (ctx.restartRequired) {
                ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.32f, 0.22f, 0.08f, 0.90f));
                ImGui::BeginChild("RestartBanner", ImVec2(0.0f, 34.0f), true);
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.35f, 1.0f),
                                   "Configuration changes saved to Config/EngineConfig.json require restarting Rvelent to take effect.");
                ImGui::EndChild();
                ImGui::PopStyleColor();
                ImGui::Spacing();
            }

            auto matchesFilter = [&](const char* label) -> bool {
                return m_Search[0] == '\0' || EditorTheme::ContainsCaseInsensitive(label, m_Search);
            };

            if (ImGui::BeginTable("SettingsSplit", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
                ImGui::TableSetupColumn("Categories", ImGuiTableColumnFlags_WidthFixed, 195.0f);
                ImGui::TableSetupColumn("Properties", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableNextRow();

                ImGui::TableSetColumnIndex(0);
                ImGui::BeginChild("SettingsCategories", ImVec2(0.0f, 0.0f));
                ImGui::TextDisabled("CATEGORIES");
                ImGui::Separator();

                const char* subCats[4]{};
                int subCount = 0;
                if (m_SegmentIdx == 0) {
                    subCats[0] = "All";
                    subCats[1] = "Viewport & Camera";
                    subCats[2] = "Content Browser";
                    subCats[3] = "Editor Layout";
                    subCount = 4;
                } else if (m_SegmentIdx == 1) {
                    subCats[0] = "All";
                    subCats[1] = "General";
                    subCats[2] = "Gameplay";
                    subCount = 3;
                } else {
                    subCats[0] = "All";
                    subCats[1] = "Window & Display";
                    subCats[2] = "Engine & Threading";
                    subCount = 3;
                }

                for (int i = 0; i < subCount; ++i) {
                    if (ImGui::Selectable(subCats[i], m_SubCategoryIdx == i)) {
                        m_SubCategoryIdx = i;
                    }
                }
                ImGui::EndChild();

                ImGui::TableSetColumnIndex(1);
                ImGui::BeginChild("SettingsBody", ImVec2(0.0f, 0.0f));

                if (m_SegmentIdx == 0) {
                    ImGui::Text("Editor Preferences");
                    ImGui::TextDisabled("Applies immediately and persists in Config/EditorPreferences.json");
                    ImGui::Separator();
                    ImGui::Spacing();

                    if (EditorWidgets::BeginPropertyTable("PreferencesTable", 210.0f)) {
                        if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 1) {
                            if (matchesFilter("Camera Move Speed")) {
                                EditorWidgets::PropertyLabel("Camera Move Speed");
                                ImGui::DragFloat("##CamSpeed", &ctx.preferences.cameraMoveSpeed, 0.1f, 0.5f, 50.0f, "%.2f");
                            }
                            if (matchesFilter("Fast Shift Multiplier")) {
                                EditorWidgets::PropertyLabel("Fast Shift Multiplier");
                                ImGui::DragFloat("##FastMult", &ctx.preferences.cameraFastMultiplier, 0.1f, 1.0f, 10.0f, "%.2f");
                            }
                            if (matchesFilter("Mouse Look Sensitivity")) {
                                EditorWidgets::PropertyLabel("Mouse Look Sensitivity");
                                ImGui::DragFloat("##MouseSens", &ctx.preferences.mouseSensitivity, 0.01f, 0.02f, 1.5f, "%.3f");
                            }
                        }
                        if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 2) {
                            if (matchesFilter("Show Engine Content")) {
                                EditorWidgets::PropertyLabel("Show Engine Content");
                                ImGui::Checkbox("##ShowEngineContent", &ctx.preferences.showEngineContent);
                            }
                            if (matchesFilter("Show Plugin Content")) {
                                EditorWidgets::PropertyLabel("Show Plugin Content");
                                ImGui::Checkbox("##ShowPluginContent", &ctx.preferences.showPluginContent);
                            }
                        }
                        if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 3) {
                            if (matchesFilter("Lock Dock Layout")) {
                                EditorWidgets::PropertyLabel("Lock Dock Layout");
                                ImGui::Checkbox("##LockDockLayout", &ctx.preferences.lockLayout);
                            }
                        }
                        EditorWidgets::EndPropertyTable();
                    }

                    ImGui::Spacing();
                    if (ImGui::Button("Save Preferences")) {
                        SavePreferences(ctx);
                    }
                } else if (m_SegmentIdx == 1) {
                    ImGui::Text("Project Settings");
                    ImGui::TextDisabled("Saved inside the active .rproj file");
                    ImGui::Separator();
                    ImGui::Spacing();

                    if (!ProjectManager::HasActiveProject()) {
                        ImGui::TextDisabled("No project currently open.");
                    } else {
                        auto& proj = ProjectManager::GetActiveProjectMutable();
                        if (EditorWidgets::BeginPropertyTable("ProjectTable", 210.0f)) {
                            if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 1) {
                                if (matchesFilter("Project Name")) {
                                    EditorWidgets::PropertyLabel("Project Name");
                                    char nameBuf[128]{};
                                    std::snprintf(nameBuf, sizeof(nameBuf), "%s", proj.name.c_str());
                                    if (ImGui::InputText("##ProjName", nameBuf, sizeof(nameBuf))) {
                                        proj.name = nameBuf;
                                    }
                                }
                                if (matchesFilter("Description")) {
                                    EditorWidgets::PropertyLabel("Description");
                                    char descBuf[256]{};
                                    std::snprintf(descBuf, sizeof(descBuf), "%s", proj.description.c_str());
                                    if (ImGui::InputText("##ProjDesc", descBuf, sizeof(descBuf))) {
                                        proj.description = descBuf;
                                    }
                                }
                            }
                            if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 2) {
                                if (matchesFilter("Startup Level")) {
                                    EditorWidgets::PropertyLabel("Startup Level");
                                    char lvlBuf[256]{};
                                    std::snprintf(lvlBuf, sizeof(lvlBuf), "%s", proj.startupLevel.c_str());
                                    if (ImGui::InputText("##StartupLevel", lvlBuf, sizeof(lvlBuf))) {
                                        proj.startupLevel = lvlBuf;
                                    }
                                }
                                if (matchesFilter("GameManager")) {
                                    EditorWidgets::PropertyLabel("GameManager");
                                    char gmBuf[128]{};
                                    std::snprintf(gmBuf, sizeof(gmBuf), "%s", proj.gameManagerClass.c_str());
                                    if (ImGui::InputText("##GameManagerClass", gmBuf, sizeof(gmBuf))) {
                                        proj.gameManagerClass = gmBuf;
                                    }
                                }
                            }
                            EditorWidgets::EndPropertyTable();
                        }

                        ImGui::Spacing();
                        if (ImGui::Button("Save Project Settings")) {
                            if (auto res = ProjectManager::SaveActiveProject(); !res) {
                                RV_ERROR("Failed to save project settings: {}", res.error().message);
                            }
                        }
                    }
                } else {
                    ImGui::Text("Engine Configuration");
                    ImGui::TextDisabled("Low-level startup settings saved to Config/EngineConfig.json (Requires Restart)");
                    ImGui::Separator();
                    ImGui::Spacing();

                    bool changed = false;
                    if (EditorWidgets::BeginPropertyTable("EngineConfigTable", 210.0f)) {
                        if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 1) {
                            if (matchesFilter("Default Window Width")) {
                                EditorWidgets::PropertyLabel("Default Window Width");
                                int width = static_cast<int>(ctx.engineConfig.defaultWindowWidth);
                                if (ImGui::DragInt("##WinW", &width, 8, 640, 3840)) {
                                    ctx.engineConfig.defaultWindowWidth = static_cast<uint32_t>(width);
                                    changed = true;
                                }
                            }
                            if (matchesFilter("Default Window Height")) {
                                EditorWidgets::PropertyLabel("Default Window Height");
                                int height = static_cast<int>(ctx.engineConfig.defaultWindowHeight);
                                if (ImGui::DragInt("##WinH", &height, 8, 480, 2160)) {
                                    ctx.engineConfig.defaultWindowHeight = static_cast<uint32_t>(height);
                                    changed = true;
                                }
                            }
                            if (matchesFilter("Default VSync")) {
                                EditorWidgets::PropertyLabel("Default VSync");
                                changed |= ImGui::Checkbox("##DefaultVSync", &ctx.engineConfig.defaultVSync);
                            }
                        }
                        if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 2) {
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
                                changed |= ImGui::DragInt("##WorkerThreads", &ctx.engineConfig.workerThreadCount, 1, 0, 64);
                            }
                        }
                        EditorWidgets::EndPropertyTable();
                    }

                    if (changed) {
                        ctx.restartRequired = true;
                    }

                    ImGui::Spacing();
                    if (ImGui::Button("Save Configuration")) {
                        ctx.restartRequired = true;
                        SaveEngineConfig(ctx);
                    }
                }

                ImGui::EndChild();
                ImGui::EndTable();
            }
        }
        ImGui::End();
    }

}
