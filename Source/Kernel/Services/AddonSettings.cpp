#include "Kernel/Services/AddonSettings.h"

#include <algorithm>
#include <fstream>
#include <sstream>

#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"
#include <nlohmann/json.hpp>

namespace Rvelent {

    namespace {
        void JsonToField(const nlohmann::json& j, AddonSettingField& field) {
            switch (field.type) {
                case AddonSettingType::Bool:
                    if (j.is_boolean()) field.boolValue = j.get<bool>();
                    break;
                case AddonSettingType::Int:
                    if (j.is_number_integer()) field.intValue = j.get<int>();
                    break;
                case AddonSettingType::Float:
                    if (j.is_number_float()) field.floatValue = j.get<float>();
                    break;
                case AddonSettingType::Vec3:
                    if (j.is_array() && j.size() == 3) {
                        field.vec3Value = {j[0].get<float>(), j[1].get<float>(), j[2].get<float>()};
                    }
                    break;
                case AddonSettingType::String:
                    if (j.is_string()) field.stringValue = j.get<std::string>();
                    break;
            }
        }

        nlohmann::json FieldToJson(const AddonSettingField& field) {
            switch (field.type) {
                case AddonSettingType::Bool: return field.boolValue;
                case AddonSettingType::Int: return field.intValue;
                case AddonSettingType::Float: return field.floatValue;
                case AddonSettingType::Vec3: return nlohmann::json::array({field.vec3Value.x, field.vec3Value.y, field.vec3Value.z});
                case AddonSettingType::String: return field.stringValue;
            }
            return nullptr;
        }

        void ResetFieldToDefault(AddonSettingField& field) {
            field.boolValue = field.defaultBool;
            field.intValue = field.defaultInt;
            field.floatValue = field.defaultFloat;
            field.vec3Value = field.defaultVec3;
            field.stringValue = field.defaultString;
        }
    }

    std::filesystem::path AddonSettingsRegistry::ResolveSectionPath(const AddonSettingsSection& section) const {
        if (section.kind == AddonKind::Framework || section.kind == AddonKind::Plugin) {
            if (!m_ProjectConfigDir.empty()) {
                return m_ProjectConfigDir / (section.addonId + ".json");
            }
            return VFS::GetEngineRoot() / "Config" / "Addons" / (section.addonId + ".json");
        }
        // Module or Extension -> engine Config/Addons/
        return VFS::GetEngineRoot() / "Config" / "Addons" / (section.addonId + ".json");
    }

    void AddonSettingsRegistry::LoadSectionFromFile(AddonSettingsSection& section) {
        const auto path = ResolveSectionPath(section);
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            // No saved file; reset to defaults
            for (auto& field : section.fields) {
                ResetFieldToDefault(field);
            }
            return;
        }

        try {
            std::ostringstream ss;
            ss << in.rdbuf();
            const auto j = nlohmann::json::parse(ss.str());
            if (j.is_object() && j.contains("fields") && j["fields"].is_object()) {
                const auto& fieldsJson = j["fields"];
                for (auto& field : section.fields) {
                    if (fieldsJson.contains(field.key)) {
                        JsonToField(fieldsJson[field.key], field);
                    } else {
                        ResetFieldToDefault(field);
                    }
                }
            }
        } catch (...) {
            // Corrupt file; reset to defaults
            for (auto& field : section.fields) {
                ResetFieldToDefault(field);
            }
        }
    }

    void AddonSettingsRegistry::SetProjectConfigDir(const std::filesystem::path& dir) {
        m_ProjectConfigDir = dir;
        for (auto& section : m_Sections) {
            if (section.kind == AddonKind::Framework || section.kind == AddonKind::Plugin) {
                LoadSectionFromFile(section);
                if (section.onChanged) {
                    section.onChanged(section);
                }
            }
        }
    }

    void AddonSettingsRegistry::RegisterSection(AddonSettingsSection section) {
        // Load saved values before registering
        LoadSectionFromFile(section);

        // Call onChanged once with loaded values (if provided)
        if (section.onChanged) {
            section.onChanged(section);
        }

        m_Sections.push_back(std::move(section));
    }

    void AddonSettingsRegistry::UnregisterSection(std::string_view addonId) {
        auto it = std::find_if(m_Sections.begin(), m_Sections.end(),
            [&](const AddonSettingsSection& s) { return s.addonId == addonId; });
        if (it != m_Sections.end()) {
            m_Sections.erase(it);
        }
    }

    bool AddonSettingsRegistry::SaveSection(std::string_view addonId) {
        auto* section = FindSection(addonId);
        if (!section) return false;

        const auto path = ResolveSectionPath(*section);
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);

        nlohmann::json j;
        j["addonId"] = section->addonId;
        j["displayName"] = section->displayName;
        j["kind"] = static_cast<uint8_t>(section->kind);
        j["category"] = section->category;
        nlohmann::json fieldsJson = nlohmann::json::object();
        for (const auto& field : section->fields) {
            fieldsJson[field.key] = FieldToJson(field);
        }
        j["fields"] = std::move(fieldsJson);

        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if (!out) {
            RV_CORE_ERROR("Failed to open add-on settings file for writing: {}", path.string());
            return false;
        }
        out << j.dump(2);
        RV_CORE_INFO("Saved add-on settings for '{}' to {}", section->addonId, path.string());
        return true;
    }

    void AddonSettingsRegistry::SaveKind(AddonKind kind) {
        for (auto& section : m_Sections) {
            if (section.kind == kind) {
                SaveSection(section.addonId);
            }
        }
    }

    AddonSettingsSection* AddonSettingsRegistry::FindSection(std::string_view addonId) {
        for (auto& section : m_Sections) {
            if (section.addonId == addonId) {
                return &section;
            }
        }
        return nullptr;
    }

    std::vector<AddonSettingsSection*> AddonSettingsRegistry::GetSectionsByKind(AddonKind kind) {
        std::vector<AddonSettingsSection*> result;
        for (auto& section : m_Sections) {
            if (section.kind == kind) {
                result.push_back(&section);
            }
        }
        return result;
    }

} // namespace Rvelent