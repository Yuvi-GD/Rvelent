#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "Kernel/Export.h"

namespace Rvelent {

    enum class AssetType : uint8_t {
        Unknown = 0,
        Level,
        Mesh,
        Texture,
        Shader
    };

    struct AssetMetadata {
        uint64_t id = 0;
        AssetType type = AssetType::Unknown;
        std::string mountScheme;
        std::string name;
        std::string virtualPath;
        std::filesystem::path physicalPath;
    };

    class AssetManager {
    public:
        static RV_RUNTIME_API void Refresh();
        static RV_RUNTIME_API const std::vector<AssetMetadata>& GetAllAssets();
        static RV_RUNTIME_API const AssetMetadata* FindById(uint64_t id);
        static RV_RUNTIME_API AssetType ClassifyExtension(const std::filesystem::path& path);
        static RV_RUNTIME_API uint64_t HashPath(const std::string& virtualPath);
    };

}
