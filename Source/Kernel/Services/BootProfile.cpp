#include "Kernel/Services/BootProfile.h"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

namespace Rvelent {

    namespace {
        WorkspaceRole ParseRole(std::string_view s) {
            if (s == "Headless") return WorkspaceRole::Headless;
            if (s == "App")      return WorkspaceRole::App;
            if (s == "Editor")   return WorkspaceRole::Editor;
            return WorkspaceRole::Game;
        }
    }

    Result<BootSpec> BootProfileIO::LoadFromFile(const std::filesystem::path& profilePath) {
        std::ifstream in(profilePath, std::ios::binary);
        if (!in) {
            return std::unexpected(Error{"Cannot open boot profile: " + profilePath.string()});
        }
        std::ostringstream ss;
        ss << in.rdbuf();

        nlohmann::json root;
        try {
            root = nlohmann::json::parse(ss.str());
        } catch (const std::exception& ex) {
            return std::unexpected(Error{"Invalid boot profile JSON: " + std::string(ex.what())});
        }

        BootSpec spec;
        spec.role = ParseRole(root.value("role", "Game"));
        const bool defaultVisual = (spec.role != WorkspaceRole::Headless);
        spec.requireWindow = root.value("requireWindow", defaultVisual);
        spec.requireRenderer = root.value("requireRenderer", defaultVisual);
        spec.allowExternalAddons = root.value("allowExternalAddons", true);
        spec.windowProps.title = root.value("title", spec.windowProps.title);
        spec.windowProps.width = root.value("width", spec.windowProps.width);
        spec.windowProps.height = root.value("height", spec.windowProps.height);
        spec.windowProps.vsync = root.value("vsync", spec.windowProps.vsync);
        spec.stackProfile = root.value("stackProfile", std::string{});
        spec.fixedTickRateHz = root.value("fixedTickRateHz", spec.fixedTickRateHz);
        spec.maxFrameDeltaSeconds = root.value("maxFrameDeltaSeconds", spec.maxFrameDeltaSeconds);
        spec.maxFixedStepsPerFrame = root.value("maxFixedStepsPerFrame", spec.maxFixedStepsPerFrame);

        if (root.contains("allowedAddons") && root["allowedAddons"].is_array()) {
            for (const auto& item : root["allowedAddons"]) {
                if (item.is_string()) {
                    spec.allowedAddons.push_back(item.get<std::string>());
                }
            }
        }

        if (root.contains("requiredAddons") && root["requiredAddons"].is_array()) {
            for (const auto& item : root["requiredAddons"]) {
                if (item.is_string()) {
                    spec.requiredAddons.push_back(item.get<std::string>());
                }
            }
        }
        return spec;
    }

    Result<void> BootProfileIO::ApplyStackProfile(BootSpec& spec, const std::filesystem::path& stackPath) {
        std::ifstream in(stackPath, std::ios::binary);
        if (!in) {
            return std::unexpected(Error{"Cannot open stack profile: " + stackPath.string()});
        }
        std::ostringstream ss;
        ss << in.rdbuf();

        nlohmann::json root;
        try {
            root = nlohmann::json::parse(ss.str());
        } catch (const std::exception& ex) {
            return std::unexpected(Error{"Invalid stack profile JSON: " + std::string(ex.what())});
        }

        auto appendUnique = [](std::vector<std::string>& list, const std::string& value) {
            if (std::find(list.begin(), list.end(), value) == list.end()) {
                list.push_back(value);
            }
        };

        if (root.contains("allowedAddons") && root["allowedAddons"].is_array()) {
            spec.allowedAddons.clear();
            for (const auto& item : root["allowedAddons"]) {
                if (item.is_string()) {
                    appendUnique(spec.allowedAddons, item.get<std::string>());
                }
            }
        }
        if (root.contains("requiredAddons") && root["requiredAddons"].is_array()) {
            for (const auto& item : root["requiredAddons"]) {
                if (item.is_string()) {
                    appendUnique(spec.requiredAddons, item.get<std::string>());
                }
            }
        }
        if (root.contains("allowExternalAddons") && root["allowExternalAddons"].is_boolean()) {
            spec.allowExternalAddons = root["allowExternalAddons"].get<bool>();
        }
        if (root.contains("fixedTickRateHz") && root["fixedTickRateHz"].is_number()) {
            spec.fixedTickRateHz = root["fixedTickRateHz"].get<float>();
        }
        if (root.contains("maxFrameDeltaSeconds") && root["maxFrameDeltaSeconds"].is_number()) {
            spec.maxFrameDeltaSeconds = root["maxFrameDeltaSeconds"].get<float>();
        }
        if (root.contains("maxFixedStepsPerFrame") && root["maxFixedStepsPerFrame"].is_number_unsigned()) {
            spec.maxFixedStepsPerFrame = root["maxFixedStepsPerFrame"].get<uint32_t>();
        }

        // Required add-ons must never be filtered out by the same stack's allowlist.
        if (!spec.allowedAddons.empty()) {
            for (const auto& required : spec.requiredAddons) {
                appendUnique(spec.allowedAddons, required);
            }
        }

        if (spec.stackProfile.empty()) {
            spec.stackProfile = stackPath.stem().string();
        }
        return {};
    }

}
