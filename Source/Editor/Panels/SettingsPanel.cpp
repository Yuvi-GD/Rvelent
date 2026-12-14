#include "Editor/Panels/SettingsPanel.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <sstream>

#include "Editor/Core/EditorContext.h"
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
            if (ctx.restartRequired) {
                ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.32f, 0.22f, 0.08f, 0.90f));
                ImGui::BeginChild("RestartBanner", ImVec2(0.0f, 34.0f), true);
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.35f, 1.0f),
                                   "Configuration changes saved to Config/EngineConfig.json require restarting Rvelent to take effect.");
                ImGui::EndChild();
                ImGui::PopStyleColor();
                ImGui::Spacing();
            }

            if (ImGui::BeginTable("SettingsSplit", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
                ImGui::TableSetupColumn("Categories", ImGuiTableColumnFlags_WidthFixed, 210.0f);
                ImGui::TableSetupColumn("Properties", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableNextRow();

                ImGui::TableSetColumnIndex(0);
                ImGui::BeginChild("SettingsCategories", ImVec2(0.0f, 0.0f));
                ImGui::TextDisabled("ALL SETTINGS");
                ImGui::Separator();

                const char* cats[] = {
                    "Preferences  [Live]",
                    "Project  [Live]",
                    "Configuration  [Restart]"
                };
                for (int i = 0; i < 3; ++i) {
                    if (ImGui::Selectable(cats[i], m_CategoryIdx == i)) {
                        m_CategoryIdx = i;
                    }
                }
                ImGui::EndChild();

                ImGui::TableSetColumnIndex(1);
                ImGui::BeginChild("SettingsBody", ImVec2(0.0f, 0.0f));

                if (m_CategoryIdx == 0) {
                    ImGui::Text("Editor Preferences");
                    ImGui::TextDisabled("Applies immediately and persists in Config/EditorPreferences.json");
                    ImGui::Separator();
                    ImGui::Spacing();

                    ImGui::DragFloat("Camera Move Speed", &ctx.preferences.cameraMoveSpeed, 0.1f, 0.5f, 50.0f);
                    ImGui::DragFloat("Fast Shift Multiplier", &ctx.preferences.cameraFastMultiplier, 0.1f, 1.0f, 10.0f);
                    ImGui::DragFloat("Mouse Look Sensitivity", &ctx.preferences.mouseSensitivity, 0.01f, 0.02f, 1.5f);
                    ImGui::Checkbox("Show Engine Content", &ctx.preferences.showEngineContent);
                    ImGui::Checkbox("Show Plugin Content", &ctx.preferences.showPluginContent);
                    ImGui::Checkbox("Lock Dock Layout", &ctx.preferences.lockLayout);

                    ImGui::Spacing();
                    if (ImGui::Button("Save Preferences")) {
                        SavePreferences(ctx);
                    }
                } else if (m_CategoryIdx == 1) {
                    ImGui::Text("Project Settings");
                    ImGui::TextDisabled("Saved inside the active .rproj file");
                    ImGui::Separator();
                    ImGui::Spacing();

                    if (!ProjectManager::HasActiveProject()) {
                        ImGui::TextDisabled("No project currently open (Engine Mode). Open or create a project under File.");
                    } else {
                        auto& proj = ProjectManager::GetActiveProjectMutable();
                        char nameBuf[128]{};
                        std::snprintf(nameBuf, sizeof(nameBuf), "%s", proj.name.c_str());
                        if (ImGui::InputText("Project Name", nameBuf, sizeof(nameBuf))) {
                            proj.name = nameBuf;
                        }

                        char lvlBuf[256]{};
                        std::snprintf(lvlBuf, sizeof(lvlBuf), "%s", proj.startupLevel.c_str());
                        if (ImGui::InputText("Startup Level", lvlBuf, sizeof(lvlBuf))) {
                            proj.startupLevel = lvlBuf;
                        }

                        char ctrlBuf[128]{};
                        std::snprintf(ctrlBuf, sizeof(ctrlBuf), "%s", proj.defaultController.c_str());
                        if (ImGui::InputText("Default Controller", ctrlBuf, sizeof(ctrlBuf))) {
                            proj.defaultController = ctrlBuf;
                        }

                        char descBuf[256]{};
                        std::snprintf(descBuf, sizeof(descBuf), "%s", proj.description.c_str());
                        if (ImGui::InputText("Description", descBuf, sizeof(descBuf))) {
                            proj.description = descBuf;
                        }

                        ImGui::Spacing();
                        if (ImGui::Button("Save Project Settings")) {
                            if (auto res = ProjectManager::SaveActiveProject(); !res) {
                                RV_ERROR("Failed to save project settings: {}", res.error().message);
                            }
                        }
                    }
                } else if (m_CategoryIdx == 2) {
                    ImGui::Text("Engine Configuration");
                    ImGui::TextDisabled("Low-level startup settings saved to Config/EngineConfig.json (Requires Restart)");
                    ImGui::Separator();
                    ImGui::Spacing();

                    bool changed = false;
                    int width = static_cast<int>(ctx.engineConfig.defaultWindowWidth);
                    int height = static_cast<int>(ctx.engineConfig.defaultWindowHeight);
                    if (ImGui::DragInt("Default Window Width", &width, 8, 640, 3840)) {
                        ctx.engineConfig.defaultWindowWidth = static_cast<uint32_t>(width);
                        changed = true;
                    }
                    if (ImGui::DragInt("Default Window Height", &height, 8, 480, 2160)) {
                        ctx.engineConfig.defaultWindowHeight = static_cast<uint32_t>(height);
                        changed = true;
                    }
                    changed |= ImGui::Checkbox("Default VSync", &ctx.engineConfig.defaultVSync);
                    changed |= ImGui::DragInt("Worker Threads (0 = Auto)", &ctx.engineConfig.workerThreadCount, 1, 0, 64);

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
