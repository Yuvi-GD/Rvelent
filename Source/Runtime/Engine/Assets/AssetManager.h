#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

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
        static void Refresh();
        static const std::vector<AssetMetadata>& GetAllAssets();
        static const AssetMetadata* FindById(uint64_t id);
        static AssetType ClassifyExtension(const std::filesystem::path& path);
        static uint64_t HashPath(const std::string& virtualPath);

    private:
        static std::vector<AssetMetadata> s_Assets;
        static std::unordered_map<uint64_t, size_t> s_IndexById;
    };

}
