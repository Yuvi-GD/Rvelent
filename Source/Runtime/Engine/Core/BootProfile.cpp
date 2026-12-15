#include "Runtime/Engine/Core/BootProfile.h"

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

        if (root.contains("requiredAddons") && root["requiredAddons"].is_array()) {
            for (const auto& item : root["requiredAddons"]) {
                if (item.is_string()) {
                    spec.requiredAddons.push_back(item.get<std::string>());
                }
            }
        }
        return spec;
    }

}
