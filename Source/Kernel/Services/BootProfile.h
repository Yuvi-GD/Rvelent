#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "Kernel/Export.h"
#include "Kernel/Types.h"
#include "Interfaces/Platform/IWindow.h"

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
        std::string stackProfile;                  // Optional stack name (Config/Stacks/<name>.json) or explicit path
        std::vector<std::string> allowedAddons;    // Non-empty allowlist restricting discovered engine add-ons
        std::vector<std::string> requiredAddons;
        float fixedTickRateHz = 60.0f;             // Configurable N Hz fixed simulation tick rate
        float maxFrameDeltaSeconds = 0.10f;        // Clamp hitches to prevent spiral of death
        uint32_t maxFixedStepsPerFrame = 8;        // Upper bound of fixed ticks per rendered frame
    };

    class BootProfileIO {
    public:
        static RV_API Result<BootSpec> LoadFromFile(const std::filesystem::path& profilePath);

        /** @brief Applies stack allow/required add-on lists and external-addon policy onto an existing spec. */
        static RV_API Result<void> ApplyStackProfile(BootSpec& spec, const std::filesystem::path& stackPath);
    };

}
