#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "Runtime/Core/Export.h"
#include "Runtime/Core/Types.h"
#include "Runtime/Interfaces/Platform/IWindow.h"

namespace Rvelent {

    enum class WorkspaceRole : uint8_t {
        Headless = 0, // Pure Kernel / CLI / Server (no window or GPU)
        App,          // Windowed tool / 2D UI application
        Game,         // Standalone game runtime
        Editor        // Full Studio / Editor workspace
    };

    /**
     * @brief Explicit boot contract describing what a host binary requires before loading Add-ons.
     */
    struct BootSpec {
        WorkspaceRole role = WorkspaceRole::Game;
        WindowProps windowProps{};
        bool requireWindow = true;
        bool requireRenderer = true;
        bool allowExternalAddons = true;
        std::vector<std::string> requiredAddons;
    };

    class BootProfileIO {
    public:
        static RV_API Result<BootSpec> LoadFromFile(const std::filesystem::path& profilePath);
    };

}
