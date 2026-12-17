#include "Editor/Panels/SettingsPanel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <sstream>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Editor/Project/ProjectManager.h"
#include "Interfaces/Framework/IProjectSession.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"
#include "Kernel/KernelHost/RvelentEngine.h"
#include "Kernel/Services/AddonSettings.h"
#include "Runtime/Assets/AssetManager.h"

namespace Rvelent {

    namespace {
        bool NearlyEqualVec3(const glm::vec3& a, const glm::vec3& b) {
            return std::abs(a.x - b.x) < 0.001f && std::abs(a.y - b.y) < 0.001f && std::abs(a.z - b.z) < 0.001f;
        }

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
                {"maxUndoSteps", ctx.preferences.maxUndoSteps},
                {"maxRecentProjects", ctx.preferences.maxRecentProjects},
                {"defaultWindowWidth", ctx.engineConfig.defaultWindowWidth},
                {"defaultWindowHeight", ctx.engineConfig.defaultWindowHeight},
                {"defaultVSync", ctx.engineConfig.defaultVSync},
                {"workerThreadCount", ctx.engineConfig.workerThreadCount},
            };
            if (ctx.simulation && ctx.simulation->HasActiveProject()) {
                const auto& proj = ctx.simulation->GetActiveProject();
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
                ctx.preferences.maxUndoSteps = j.value("maxUndoSteps", ctx.preferences.maxUndoSteps);
                ctx.commandHistory.SetMaxHistory(static_cast<size_t>(std::max(4, ctx.preferences.maxUndoSteps)));
                ctx.preferences.maxRecentProjects = std::clamp(
                    j.value("maxRecentProjects", ctx.preferences.maxRecentProjects), 1, 50);

                ctx.engineConfig.defaultWindowWidth = j.value("defaultWindowWidth", ctx.engineConfig.defaultWindowWidth);
                ctx.engineConfig.defaultWindowHeight = j.value("defaultWindowHeight", ctx.engineConfig.defaultWindowHeight);
                ctx.engineConfig.defaultVSync = j.value("defaultVSync", ctx.engineConfig.defaultVSync);
                ctx.engineConfig.workerThreadCount = j.value("workerThreadCount", ctx.engineConfig.workerThreadCount);

                if (ctx.simulation && ctx.simulation->HasActiveProject() && j.contains("projName")) {
                    auto& proj = ctx.simulation->GetActiveProjectMutable();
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
                ctx.preferences.maxUndoSteps = j.value("maxUndoSteps", ctx.preferences.maxUndoSteps);
                ctx.commandHistory.SetMaxHistory(static_cast<size_t>(std::max(4, ctx.preferences.maxUndoSteps)));
                ctx.preferences.maxRecentProjects = std::clamp(
                    j.value("maxRecentProjects", ctx.preferences.maxRecentProjects), 1, 50);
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
                if (j.contains("activeModules") && j["activeModules"].is_object()) {
                    ctx.engineConfig.activeModules.clear();
                    for (auto it = j["activeModules"].begin(); it != j["activeModules"].end(); ++it) {
                        if (it.value().is_string()) {
                            ctx.engineConfig.activeModules[it.key()] = it.value().get<std::string>();
                        }
                    }
                }
                if (j.contains("disabledAddons") && j["disabledAddons"].is_array()) {
                    ctx.engineConfig.disabledAddons.clear();
                    for (const auto& item : j["disabledAddons"]) {
                        if (item.is_string()) {
                            ctx.engineConfig.disabledAddons.push_back(item.get<std::string>());
                        }
                    }
                }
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
            {"maxUndoSteps", ctx.preferences.maxUndoSteps},
            {"maxRecentProjects", ctx.preferences.maxRecentProjects},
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
        if (!ctx.engineConfig.activeModules.empty()) {
            nlohmann::json activeObj = nlohmann::json::object();
            for (const auto& [iface, modId] : ctx.engineConfig.activeModules) {
                activeObj[iface] = modId;
            }
            j["activeModules"] = std::move(activeObj);
        }
        if (!ctx.engineConfig.disabledAddons.empty()) {
            j["disabledAddons"] = ctx.engineConfig.disabledAddons;
        }
        if (std::ofstream out(path, std::ios::binary | std::ios::trunc); out) {
            out << j.dump(2);
            RV_INFO("Saved Engine Configuration to {} (restart required)", path.string());
        }
    }

    void SettingsPanel::DrawAddonSettingsSection(EditorContext& ctx, AddonSettingsSection* section, bool& restartRequired) {
        if (!section || section->fields.empty()) return;

        if (EditorWidgets::BeginSection(section->displayName.c_str(), true)) {
            if (EditorWidgets::BeginPropertyTable(("AddonSettings_" + section->addonId).c_str(), 220.0f)) {
                for (auto& field : section->fields) {
                    bool fieldChanged = false;
                    bool fieldDeactivated = false;

                    switch (field.type) {
                        case AddonSettingType::Bool: {
                            EditorWidgets::PropertyLabel(field.label.c_str());
                            const bool mod = (field.boolValue != field.defaultBool);
                            if (ImGui::Checkbox(("##" + field.key).c_str(), &field.boolValue)) {
                                fieldChanged = true;
                            }
                            if (EditorWidgets::ResetPropertyButton(("Rst" + field.key).c_str(), mod)) {
                                field.boolValue = field.defaultBool;
                                fieldChanged = true;
                            }
                            break;
                        }
                        case AddonSettingType::Int: {
                            EditorWidgets::PropertyLabel(field.label.c_str());
                            const bool mod = (field.intValue != field.defaultInt);
                            if (mod) ImGui::SetNextItemWidth(-46.0f);
                            if (ImGui::DragInt(("##" + field.key).c_str(), &field.intValue, 1, static_cast<int>(field.minValue), static_cast<int>(field.maxValue))) {
                                fieldChanged = true;
                            }
                            if (EditorWidgets::ResetPropertyButton(("Rst" + field.key).c_str(), mod)) {
                                field.intValue = field.defaultInt;
                                fieldChanged = true;
                            }
                            break;
                        }
                        case AddonSettingType::Float: {
                            EditorWidgets::PropertyLabel(field.label.c_str());
                            const bool mod = std::abs(field.floatValue - field.defaultFloat) > 0.001f;
                            if (mod) ImGui::SetNextItemWidth(-46.0f);
                            if (ImGui::DragFloat(("##" + field.key).c_str(), &field.floatValue, 0.01f, field.minValue, field.maxValue, "%.3f")) {
                                fieldChanged = true;
                            }
                            if (EditorWidgets::ResetPropertyButton(("Rst" + field.key).c_str(), mod)) {
                                field.floatValue = field.defaultFloat;
                                fieldChanged = true;
                            }
                            break;
                        }
                        case AddonSettingType::Vec3: {
                            bool done = false;
                            const std::string snapBefore = ctx.world ? ctx.world->SerializeToString() : "";
                            EditorWidgets::PropertyLabel(field.label.c_str());
                            if (EditorWidgets::PropertyVec3(field.label.c_str(), &field.vec3Value.x, field.defaultVec3.x, 0.1f, &done)) {
                                fieldChanged = true;
                                fieldDeactivated = done;
                            }
                            if (EditorWidgets::ResetPropertyButton(("Rst" + field.key).c_str(), !NearlyEqualVec3(field.vec3Value, field.defaultVec3))) {
                                field.vec3Value = field.defaultVec3;
                                fieldChanged = true;
                            }
                            break;
                        }
                        case AddonSettingType::String: {
                            EditorWidgets::PropertyLabel(field.label.c_str());
                            const bool mod = (field.stringValue != field.defaultString);
                            if (mod) ImGui::SetNextItemWidth(-46.0f);
                            char buf[256]{};
                            std::snprintf(buf, sizeof(buf), "%s", field.stringValue.c_str());
                            if (ImGui::InputText(("##" + field.key).c_str(), buf, sizeof(buf))) {
                                field.stringValue = buf;
                                fieldChanged = true;
                            }
                            if (EditorWidgets::ResetPropertyButton(("Rst" + field.key).c_str(), mod)) {
                                field.stringValue = field.defaultString;
                                fieldChanged = true;
                            }
                            break;
                        }
                    }

                    if (fieldChanged) {
                        if (section->onChanged) {
                            section->onChanged(*section);
                        }
                        if (field.requiresRestart) {
                            restartRequired = true;
                        }
                    }
                }
                EditorWidgets::EndPropertyTable();
            }
        }
    }

    void SettingsPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open) {
            return;
        }

        const auto& pal = EditorTheme::GetPalette();
        const EditorPreferences prefDefaults{};
        const EngineLaunchConfig cfgDefaults{};

        // Get AddonSettingsRegistry from kernel services
        AddonSettingsRegistry* settingsReg = nullptr;
        if (ctx.engine) {
            settingsReg = ctx.engine->GetServices().TryGet<AddonSettingsRegistry>();
        }

        if (ImGui::Begin("Settings", &m_Open)) {
            const char* segmentNames[] = {"Preferences", "Project", "Configuration [Restart]"};
            for (int i = 0; i < 3; ++i) {
                if (i > 0) ImGui::SameLine(0.0f, 6.0f);
                if (EditorWidgets::AccentButton(segmentNames[i], m_SegmentIdx == i, ImVec2(0.0f, 28.0f))) {
                    if (m_SegmentIdx != i) {
                        m_SegmentIdx = i;
                        m_SubCategoryIdx = 0;
                        m_SelectedAddonId.clear();
                    }
                }
            }

            const float rightControlsW = 326.0f;
            ImGui::SameLine();
            const float rightX = ImGui::GetWindowContentRegionMax().x - rightControlsW;
            if (rightX > ImGui::GetCursorPosX() + 12.0f) {
                ImGui::SetCursorPosX(rightX);
            }
            ImGui::SetNextItemWidth(220.0f);
            ImGui::InputTextWithHint("##SettingsSearch", "Search settings...", m_Search, sizeof(m_Search));

            ImGui::SameLine();
            const char* saveLabel = m_SegmentIdx == 2 ? "Apply" : "Save";
            if (EditorWidgets::GreenAddButton(saveLabel, ImVec2(96.0f, 28.0f))) {
                if (m_SegmentIdx == 0) {
                    SavePreferences(ctx);
                    if (settingsReg) settingsReg->SaveKind(AddonKind::Extension);
                } else if (m_SegmentIdx == 1) {
                    if (ctx.simulation && ctx.simulation->HasActiveProject()) {
                        if (auto res = ProjectManager::SaveProject(ctx.simulation->GetActiveProject()); !res) {
                            RV_ERROR("Failed to save project settings: {}", res.error().message);
                        }
                    }
                    if (settingsReg) {
                        settingsReg->SaveKind(AddonKind::Framework);
                        settingsReg->SaveKind(AddonKind::Plugin);
                    }
                } else {
                    ctx.restartRequired = true;
                    if (settingsReg) settingsReg->SaveKind(AddonKind::Module);
                }
            }

            ImGui::Separator();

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

                ImGui::TableSetColumnIndex(0);
                ImGui::BeginChild("SettingsCategories", ImVec2(0.0f, 0.0f));
                if (ImGui::Selectable("All Sections", m_SubCategoryIdx == 0 && m_SelectedAddonId.empty())) {
                    m_SubCategoryIdx = 0;
                    m_SelectedAddonId.clear();
                }
                ImGui::Spacing();

                auto drawSidebarGroup = [&](const char* groupTitle, const std::vector<std::pair<std::string, std::string>>& items) {
                    if (items.empty()) return;
                    ImGui::Separator();
                    ImGui::TextDisabled("%s", groupTitle);
                    for (const auto& [id, label] : items) {
                        ImGui::Indent(8.0f);
                        const bool selected = (m_SelectedAddonId == id);
                        if (ImGui::Selectable(label.c_str(), selected)) {
                            if (selected) {
                                m_SelectedAddonId.clear();
                                m_SubCategoryIdx = 0;
                            } else {
                                m_SelectedAddonId = id;
                                m_SubCategoryIdx = -1; // Indicates single add-on view
                            }
                        }
                        ImGui::Unindent(8.0f);
                    }
                    ImGui::Spacing();
                };

                if (m_SegmentIdx == 0) { // Preferences
                    // Built-in sections
                    if (m_SelectedAddonId.empty()) {
                        const char* lvlItems[] = {"Viewport & Camera"};
                        const int lvlIds[] = {1};
                        auto drawBuiltinGroup = [&](const char* groupTitle, const char* const* items, const int* ids, int count) {
                            ImGui::Separator();
                            ImGui::TextDisabled("%s", groupTitle);
                            for (int i = 0; i < count; ++i) {
                                ImGui::Indent(8.0f);
                                if (ImGui::Selectable(items[i], m_SubCategoryIdx == ids[i] && m_SelectedAddonId.empty())) {
                                    m_SubCategoryIdx = ids[i];
                                    m_SelectedAddonId.clear();
                                }
                                ImGui::Unindent(8.0f);
                            }
                            ImGui::Spacing();
                        };
                        drawBuiltinGroup("LEVEL EDITOR", lvlItems, lvlIds, 1);

                        const char* ctItems[] = {"Content Browser"};
                        const int ctIds[] = {2};
                        drawBuiltinGroup("CONTENT", ctItems, ctIds, 1);

                        const char* uiItems[] = {"Layout & Undo History"};
                        const int uiIds[] = {3};
                        drawBuiltinGroup("WORKFLOW", uiItems, uiIds, 1);
                    }

                    // Extensions (AddonKind::Extension)
                    if (settingsReg) {
                        std::vector<std::pair<std::string, std::string>> extItems;
                        for (auto* section : settingsReg->GetSectionsByKind(AddonKind::Extension)) {
                            const std::string groupLabel = "EXTENSIONS - " + section->category;
                            extItems.emplace_back(section->addonId, section->displayName + " (" + section->category + ")");
                        }
                        drawSidebarGroup("EXTENSIONS", extItems);
                    }
                } else if (m_SegmentIdx == 1) { // Project Settings
                    if (!ctx.simulation || !ctx.simulation->HasActiveProject()) {
                        ImGui::TextDisabled("No active project loaded.");
                    } else {
                        // Built-in sections
                        if (m_SelectedAddonId.empty()) {
                            const char* genItems[] = {"Project Metadata"};
                            const int genIds[] = {1};
                            auto drawBuiltinGroup = [&](const char* groupTitle, const char* const* items, const int* ids, int count) {
                                ImGui::Separator();
                                ImGui::TextDisabled("%s", groupTitle);
                                for (int i = 0; i < count; ++i) {
                                    ImGui::Indent(8.0f);
                                    if (ImGui::Selectable(items[i], m_SubCategoryIdx == ids[i] && m_SelectedAddonId.empty())) {
                                        m_SubCategoryIdx = ids[i];
                                        m_SelectedAddonId.clear();
                                    }
                                    ImGui::Unindent(8.0f);
                                }
                                ImGui::Spacing();
                            };
                            drawBuiltinGroup("PROJECT", genItems, genIds, 1);

                            const char* gmItems[] = {"Maps & Modes"};
                            const int gmIds[] = {2};
                            drawBuiltinGroup("GAMEPLAY", gmItems, gmIds, 1);
                        }

                        // Frameworks (AddonKind::Framework) and Plugins (AddonKind::Plugin)
                        if (settingsReg) {
                            std::vector<std::pair<std::string, std::string>> fwItems;
                            for (auto* section : settingsReg->GetSectionsByKind(AddonKind::Framework)) {
                                fwItems.emplace_back(section->addonId, section->displayName + " (" + section->category + ")");
                            }
                            drawSidebarGroup("FRAMEWORKS", fwItems);

                            std::vector<std::pair<std::string, std::string>> plItems;
                            for (auto* section : settingsReg->GetSectionsByKind(AddonKind::Plugin)) {
                                plItems.emplace_back(section->addonId, section->displayName + " (" + section->category + ")");
                            }
                            drawSidebarGroup("PLUGINS", plItems);
                        }
                    }
                } else { // Engine Configuration
                    // Built-in sections
                    if (m_SelectedAddonId.empty()) {
                        const char* winItems[] = {"Window & Display"};
                        const int winIds[] = {1};
                        auto drawBuiltinGroup = [&](const char* groupTitle, const char* const* items, const int* ids, int count) {
                            ImGui::Separator();
                            ImGui::TextDisabled("%s", groupTitle);
                            for (int i = 0; i < count; ++i) {
                                ImGui::Indent(8.0f);
                                if (ImGui::Selectable(items[i], m_SubCategoryIdx == ids[i] && m_SelectedAddonId.empty())) {
                                    m_SubCategoryIdx = ids[i];
                                    m_SelectedAddonId.clear();
                                }
                                ImGui::Unindent(8.0f);
                            }
                            ImGui::Spacing();
                        };
                        drawBuiltinGroup("DISPLAY", winItems, winIds, 1);

                        const char* engItems[] = {"Engine & Threading"};
                        const int engIds[] = {2};
                        drawBuiltinGroup("SYSTEM", engItems, engIds, 1);
                    }

                    // Modules (AddonKind::Module)
                    if (settingsReg) {
                        std::vector<std::pair<std::string, std::string>> modItems;
                        for (auto* section : settingsReg->GetSectionsByKind(AddonKind::Module)) {
                            modItems.emplace_back(section->addonId, section->displayName + " (" + section->category + ")");
                        }
                        drawSidebarGroup("MODULES", modItems);
                    }
                }
                ImGui::EndChild();

                ImGui::TableSetColumnIndex(1);
                ImGui::BeginChild("SettingsBody", ImVec2(0.0f, 0.0f));

                bool restartRequired = false;

                if (m_SegmentIdx == 0) { // Preferences
                    if (m_SelectedAddonId.empty()) {
                        if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 1) {
                            if (EditorWidgets::BeginSection("Viewport & Camera", true)) {
                                if (EditorWidgets::BeginPropertyTable("PrefCamTable", 220.0f)) {
                                    if (matchesFilter("Camera Move Speed")) {
                                        EditorWidgets::PropertyLabel("Camera Move Speed");
                                        const bool mod = std::abs(ctx.preferences.cameraMoveSpeed - prefDefaults.cameraMoveSpeed) > 0.01f;
                                        if (mod) ImGui::SetNextItemWidth(-46.0f);
                                        ImGui::DragFloat("##CamSpeed", &ctx.preferences.cameraMoveSpeed, 0.1f, 0.5f, 50.0f, "%.2f");
                                        captureActivate();
                                        commitDeactivate("Edit Camera Move Speed");
                                        if (EditorWidgets::ResetPropertyButton("RstCamSpd", mod)) {
                                            const std::string b = SerializeSettingsSnapshot(ctx);
                                            ctx.preferences.cameraMoveSpeed = prefDefaults.cameraMoveSpeed;
                                            recordDiscreteUndo("Reset Camera Move Speed", b);
                                        }
                                    }
                                    if (matchesFilter("Fast Shift Multiplier")) {
                                        EditorWidgets::PropertyLabel("Fast Shift Multiplier");
                                        const bool mod = std::abs(ctx.preferences.cameraFastMultiplier - prefDefaults.cameraFastMultiplier) > 0.01f;
                                        if (mod) ImGui::SetNextItemWidth(-46.0f);
                                        ImGui::DragFloat("##FastMult", &ctx.preferences.cameraFastMultiplier, 0.1f, 1.0f, 10.0f, "%.2f");
                                        captureActivate();
                                        commitDeactivate("Edit Fast Shift Multiplier");
                                        if (EditorWidgets::ResetPropertyButton("RstFastMult", mod)) {
                                            const std::string b = SerializeSettingsSnapshot(ctx);
                                            ctx.preferences.cameraFastMultiplier = prefDefaults.cameraFastMultiplier;
                                            recordDiscreteUndo("Reset Fast Shift Multiplier", b);
                                        }
                                    }
                                    if (matchesFilter("Mouse Look Sensitivity")) {
                                        EditorWidgets::PropertyLabel("Mouse Look Sensitivity");
                                        const bool mod = std::abs(ctx.preferences.mouseSensitivity - prefDefaults.mouseSensitivity) > 0.005f;
                                        if (mod) ImGui::SetNextItemWidth(-46.0f);
                                        ImGui::DragFloat("##MouseSens", &ctx.preferences.mouseSensitivity, 0.01f, 0.02f, 1.5f, "%.3f");
                                        captureActivate();
                                        commitDeactivate("Edit Mouse Sensitivity");
                                        if (EditorWidgets::ResetPropertyButton("RstSens", mod)) {
                                            const std::string b = SerializeSettingsSnapshot(ctx);
                                            ctx.preferences.mouseSensitivity = prefDefaults.mouseSensitivity;
                                            recordDiscreteUndo("Reset Mouse Sensitivity", b);
                                        }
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
                                        const bool mod = (ctx.preferences.showEngineContent != prefDefaults.showEngineContent);
                                        const std::string before = SerializeSettingsSnapshot(ctx);
                                        if (ImGui::Checkbox("##ShowEngineContent", &ctx.preferences.showEngineContent)) {
                                            recordDiscreteUndo("Toggle Show Engine Content", before);
                                        }
                                        if (EditorWidgets::ResetPropertyButton("RstEngCont", mod)) {
                                            const std::string b = SerializeSettingsSnapshot(ctx);
                                            ctx.preferences.showEngineContent = prefDefaults.showEngineContent;
                                            recordDiscreteUndo("Reset Show Engine Content", b);
                                        }
                                    }
                                    if (matchesFilter("Show Plugin Content")) {
                                        EditorWidgets::PropertyLabel("Show Plugin Content");
                                        const bool mod = (ctx.preferences.showPluginContent != prefDefaults.showPluginContent);
                                        const std::string before = SerializeSettingsSnapshot(ctx);
                                        if (ImGui::Checkbox("##ShowPluginContent", &ctx.preferences.showPluginContent)) {
                                            recordDiscreteUndo("Toggle Show Plugin Content", before);
                                        }
                                        if (EditorWidgets::ResetPropertyButton("RstPlgCont", mod)) {
                                            const std::string b = SerializeSettingsSnapshot(ctx);
                                            ctx.preferences.showPluginContent = prefDefaults.showPluginContent;
                                            recordDiscreteUndo("Reset Show Plugin Content", b);
                                        }
                                    }
                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }

                        if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 3) {
                            if (EditorWidgets::BeginSection("Layout & Undo History", true)) {
                                if (EditorWidgets::BeginPropertyTable("PrefLayoutTable", 220.0f)) {
                                    if (matchesFilter("Lock Dock Layout")) {
                                        EditorWidgets::PropertyLabel("Lock Dock Layout");
                                        const bool mod = (ctx.preferences.lockLayout != prefDefaults.lockLayout);
                                        const std::string before = SerializeSettingsSnapshot(ctx);
                                        if (ImGui::Checkbox("##LockDockLayout", &ctx.preferences.lockLayout)) {
                                            recordDiscreteUndo("Toggle Lock Layout", before);
                                        }
                                        if (EditorWidgets::ResetPropertyButton("RstLock", mod)) {
                                            const std::string b = SerializeSettingsSnapshot(ctx);
                                            ctx.preferences.lockLayout = prefDefaults.lockLayout;
                                            recordDiscreteUndo("Reset Lock Layout", b);
                                        }
                                    }
                                    if (matchesFilter("Max Undo History Steps")) {
                                        EditorWidgets::PropertyLabel("Max Undo History Steps");
                                        const bool mod = (ctx.preferences.maxUndoSteps != prefDefaults.maxUndoSteps);
                                        if (mod) ImGui::SetNextItemWidth(-46.0f);
                                        if (ImGui::DragInt("##MaxUndoSteps", &ctx.preferences.maxUndoSteps, 1, 8, 512)) {
                                            ctx.preferences.maxUndoSteps = std::clamp(ctx.preferences.maxUndoSteps, 8, 512);
                                            ctx.commandHistory.SetMaxHistory(static_cast<size_t>(ctx.preferences.maxUndoSteps));
                                        }
                                        captureActivate();
                                        commitDeactivate("Edit Max Undo Steps");
                                        if (EditorWidgets::ResetPropertyButton("RstUndoMax", mod)) {
                                            const std::string b = SerializeSettingsSnapshot(ctx);
                                            ctx.preferences.maxUndoSteps = prefDefaults.maxUndoSteps;
                                            ctx.commandHistory.SetMaxHistory(static_cast<size_t>(ctx.preferences.maxUndoSteps));
                                            recordDiscreteUndo("Reset Max Undo Steps", b);
                                        }
                                    }
                                    if (matchesFilter("Max Recent Projects")) {
                                        EditorWidgets::PropertyLabel("Max Recent Projects");
                                        const bool mod = (ctx.preferences.maxRecentProjects != prefDefaults.maxRecentProjects);
                                        if (mod) ImGui::SetNextItemWidth(-46.0f);
                                        if (ImGui::DragInt("##MaxRecentProjects", &ctx.preferences.maxRecentProjects, 1, 1, 50)) {
                                            ctx.preferences.maxRecentProjects = std::clamp(ctx.preferences.maxRecentProjects, 1, 50);
                                        }
                                        captureActivate();
                                        commitDeactivate("Edit Max Recent Projects");
                                        if (EditorWidgets::ResetPropertyButton("RstRecentMax", mod)) {
                                            const std::string b = SerializeSettingsSnapshot(ctx);
                                            ctx.preferences.maxRecentProjects = prefDefaults.maxRecentProjects;
                                            recordDiscreteUndo("Reset Max Recent Projects", b);
                                        }
                                    }
                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }
                    } else if (settingsReg) {
                        // Show specific extension settings
                        if (auto* section = settingsReg->FindSection(m_SelectedAddonId)) {
                            DrawAddonSettingsSection(ctx, section, restartRequired);
                        }
                    }
                } else if (m_SegmentIdx == 1) { // Project Settings
                    if (!ctx.simulation || !ctx.simulation->HasActiveProject()) {
                        ImGui::TextDisabled("No active project loaded.");
                    } else {
                        auto& proj = ctx.simulation->GetActiveProjectMutable();

                        if (m_SelectedAddonId.empty()) {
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
                        } else if (settingsReg) {
                            // Show specific framework or plugin settings
                            if (auto* section = settingsReg->FindSection(m_SelectedAddonId)) {
                                DrawAddonSettingsSection(ctx, section, restartRequired);
                            }
                        }
                    }
                } else { // Engine Configuration
                    bool changed = false;
                    if (m_SelectedAddonId.empty()) {
                        if (m_SubCategoryIdx == 0 || m_SubCategoryIdx == 1) {
                            if (EditorWidgets::BeginSection("Window & Display", true)) {
                                if (EditorWidgets::BeginPropertyTable("CfgDisplayTable", 220.0f)) {
                                    if (matchesFilter("Default Window Width")) {
                                        EditorWidgets::PropertyLabel("Default Window Width");
                                        const bool mod = (ctx.engineConfig.defaultWindowWidth != cfgDefaults.defaultWindowWidth);
                                        if (mod) ImGui::SetNextItemWidth(-46.0f);
                                        int width = static_cast<int>(ctx.engineConfig.defaultWindowWidth);
                                        if (ImGui::DragInt("##WinW", &width, 8, 640, 3840)) {
                                            ctx.engineConfig.defaultWindowWidth = static_cast<uint32_t>(width);
                                            changed = true;
                                        }
                                        captureActivate();
                                        commitDeactivate("Edit Default Width");
                                        if (EditorWidgets::ResetPropertyButton("RstWinW", mod)) {
                                            const std::string b = SerializeSettingsSnapshot(ctx);
                                            ctx.engineConfig.defaultWindowWidth = cfgDefaults.defaultWindowWidth;
                                            changed = true;
                                            recordDiscreteUndo("Reset Default Width", b);
                                        }
                                    }
                                    if (matchesFilter("Default Window Height")) {
                                        EditorWidgets::PropertyLabel("Default Window Height");
                                        const bool mod = (ctx.engineConfig.defaultWindowHeight != cfgDefaults.defaultWindowHeight);
                                        if (mod) ImGui::SetNextItemWidth(-46.0f);
                                        int height = static_cast<int>(ctx.engineConfig.defaultWindowHeight);
                                        if (ImGui::DragInt("##WinH", &height, 8, 480, 2160)) {
                                            ctx.engineConfig.defaultWindowHeight = static_cast<uint32_t>(height);
                                            changed = true;
                                        }
                                        captureActivate();
                                        commitDeactivate("Edit Default Height");
                                        if (EditorWidgets::ResetPropertyButton("RstWinH", mod)) {
                                            const std::string b = SerializeSettingsSnapshot(ctx);
                                            ctx.engineConfig.defaultWindowHeight = cfgDefaults.defaultWindowHeight;
                                            changed = true;
                                            recordDiscreteUndo("Reset Default Height", b);
                                        }
                                    }
                                    if (matchesFilter("Default VSync")) {
                                        EditorWidgets::PropertyLabel("Default VSync");
                                        const bool mod = (ctx.engineConfig.defaultVSync != cfgDefaults.defaultVSync);
                                        const std::string before = SerializeSettingsSnapshot(ctx);
                                        if (ImGui::Checkbox("##DefaultVSync", &ctx.engineConfig.defaultVSync)) {
                                            changed = true;
                                            recordDiscreteUndo("Toggle VSync", before);
                                        }
                                        if (EditorWidgets::ResetPropertyButton("RstVSync", mod)) {
                                            const std::string b = SerializeSettingsSnapshot(ctx);
                                            ctx.engineConfig.defaultVSync = cfgDefaults.defaultVSync;
                                            changed = true;
                                            recordDiscreteUndo("Reset VSync", b);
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
                                        const bool mod = (ctx.engineConfig.workerThreadCount != cfgDefaults.workerThreadCount);
                                        if (mod) ImGui::SetNextItemWidth(-46.0f);
                                        if (ImGui::DragInt("##WorkerThreads", &ctx.engineConfig.workerThreadCount, 1, 0, 64)) {
                                            changed = true;
                                        }
                                        captureActivate();
                                        commitDeactivate("Edit Worker Threads");
                                        if (EditorWidgets::ResetPropertyButton("RstWorkers", mod)) {
                                            const std::string b = SerializeSettingsSnapshot(ctx);
                                            ctx.engineConfig.workerThreadCount = cfgDefaults.workerThreadCount;
                                            changed = true;
                                            recordDiscreteUndo("Reset Worker Threads", b);
                                        }
                                    }
                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }
                    } else if (settingsReg) {
                        // Show specific module settings
                        if (auto* section = settingsReg->FindSection(m_SelectedAddonId)) {
                            DrawAddonSettingsSection(ctx, section, restartRequired);
                        }
                    }

                    if (changed || restartRequired) {
                        ctx.restartRequired = true;
                    }
                }

                ImGui::EndChild();
                ImGui::EndTable();
            }
        }
        ImGui::End();
    }

} // namespace Rvelent