#pragma once

#include <string>
#include <string_view>

#include "Runtime/Core/Export.h"

namespace Rvelent {

    /**
     * @brief Pre-window boot checkpoint and crash trap guard.
     * Tracks the currently loading Add-on in Logs/BootState.lock so a crash during
     * native binary loading is logged to Logs/CrashReport.log and quarantined on next boot.
     */
    class CrashGuard {
    public:
        static RV_API void BeginBoot(std::string_view roleLabel);
        static RV_API void SetActiveAddon(std::string_view addonId);
        static RV_API void MarkBootSucceeded();
        static RV_API std::string ConsumePreviousCrashedAddon();
    };

}
