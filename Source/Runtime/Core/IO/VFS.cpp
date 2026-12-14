#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Core/Diagnostics/Log.h"

namespace Rvelent {

    namespace {
        std::filesystem::path s_ProjectRoot;
        std::filesystem::path s_ContentRoot;
    }

    void VFS::Initialize() {
        auto dir = std::filesystem::current_path();
        for (int i = 0; i < 6; ++i) {
            if (std::filesystem::exists(dir / "Content") || std::filesystem::exists(dir / "CMakeLists.txt")) {
                s_ProjectRoot = dir;
                break;
            }
            if (!dir.has_parent_path() || dir.parent_path() == dir) {
                break;
            }
            dir = dir.parent_path();
        }

        if (s_ProjectRoot.empty()) {
            s_ProjectRoot = std::filesystem::current_path();
        }

        s_ContentRoot = s_ProjectRoot / "Content";
        std::error_code ec;
        std::filesystem::create_directories(s_ContentRoot, ec);
        std::filesystem::create_directories(s_ContentRoot / "Levels", ec);

        RV_CORE_INFO("VFS mounted content:// -> {}", s_ContentRoot.string());
    }

    const std::filesystem::path& VFS::GetProjectRoot() {
        return s_ProjectRoot;
    }

    const std::filesystem::path& VFS::GetContentRoot() {
        return s_ContentRoot;
    }

    std::filesystem::path VFS::Resolve(std::string_view virtualPath) {
        constexpr std::string_view kPrefix = "content://";
        if (virtualPath.starts_with(kPrefix)) {
            return s_ContentRoot / std::filesystem::path(virtualPath.substr(kPrefix.size()));
        }
        return std::filesystem::path(virtualPath);
    }

    std::string VFS::ToVirtual(const std::filesystem::path& physicalPath) {
        std::error_code ec;
        const auto rel = std::filesystem::relative(physicalPath, s_ContentRoot, ec);
        if (ec || rel.empty()) {
            return physicalPath.generic_string();
        }
        return "content://" + rel.generic_string();
    }

}
