#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace Rvelent {

    class VFS {
    public:
        static void Initialize();

        static const std::filesystem::path& GetProjectRoot();
        static const std::filesystem::path& GetContentRoot();

        static std::filesystem::path Resolve(std::string_view virtualPath);
        static std::string ToVirtual(const std::filesystem::path& physicalPath);
    };

}
