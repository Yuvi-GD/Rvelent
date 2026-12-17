#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "Kernel/Export.h"

namespace Rvelent {

    /**
     * @brief Cross-platform OS shared library handle without external HAL dependencies.
     */
    class DynamicLibrary {
    public:
        DynamicLibrary() = default;
        ~DynamicLibrary() = default;

        RV_API bool Load(const std::filesystem::path& path, std::string& outError);
        RV_API void* GetSymbol(const char* symbolName) const;
        RV_API void Unload();

        bool IsLoaded() const { return m_Handle != nullptr; }
        void* GetNativeHandle() const { return m_Handle; }

    private:
        void* m_Handle = nullptr;
    };

    /**
     * @brief Cross-platform detached process launcher for Kernel & Editor restarts.
     */
    class OSProcess {
    public:
        static RV_API bool LaunchDetached(
            const std::filesystem::path& exePath,
            const std::vector<std::string>& args,
            std::string& outError);

        /** @brief Resolves the current user's Documents directory (empty only if no OS fallback exists). */
        static RV_API std::filesystem::path GetUserDocumentsDir();
    };

}
