#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include <glm/glm.hpp>

#include "Kernel/Export.h"
#include "Kernel/InterfaceId.h"
#include "Kernel/Services/AddonManifest.h"
#include "Kernel/Types.h"

namespace Rvelent {

    enum class AddonSettingType : uint8_t { Bool = 0, Int, Float, Vec3, String };

    struct AddonSettingField {
        std::string key;
        std::string label;
        AddonSettingType type = AddonSettingType::Bool;
        bool defaultBool = false;
        int defaultInt = 0;
        float defaultFloat = 0.0f;
        glm::vec3 defaultVec3{0.0f};
        std::string defaultString;
        float minValue = 0.0f;
        float maxValue = 1.0f;
        bool requiresRestart = false;

        // Runtime values (populated from JSON or defaults)
        bool boolValue = false;
        int intValue = 0;
        float floatValue = 0.0f;
        glm::vec3 vec3Value{0.0f};
        std::string stringValue;
    };

    struct AddonSettingsSection {
        std::string addonId;
        std::string displayName;
        AddonKind kind = AddonKind::Module;
        std::string category = "General";
        std::vector<AddonSettingField> fields;
        std::function<void(const AddonSettingsSection&)> onChanged;
    };

    class AddonSettingsRegistry {
    public:
        RV_INTERFACE_NAME(AddonSettingsRegistry)
        virtual ~AddonSettingsRegistry() = default;

        // Kernel API (non-virtual, implemented in concrete class)
        RV_KERNEL_API void SetProjectConfigDir(const std::filesystem::path& dir);
        RV_KERNEL_API void RegisterSection(AddonSettingsSection section);
        RV_KERNEL_API void UnregisterSection(std::string_view addonId);
        RV_KERNEL_API bool SaveSection(std::string_view addonId);
        RV_KERNEL_API void SaveKind(AddonKind kind);
        RV_KERNEL_API AddonSettingsSection* FindSection(std::string_view addonId);
        RV_KERNEL_API std::vector<AddonSettingsSection*> GetSectionsByKind(AddonKind kind);

    private:
        std::filesystem::path m_ProjectConfigDir;
        std::vector<AddonSettingsSection> m_Sections;

        std::filesystem::path ResolveSectionPath(const AddonSettingsSection& section) const;
        void LoadSectionFromFile(AddonSettingsSection& section);
    };

} // namespace Rvelent