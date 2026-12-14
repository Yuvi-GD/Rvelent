#include "Runtime/Engine/Assets/AssetManager.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/Hash/Hash.h"
#include "Runtime/Core/IO/VFS.h"

#include <algorithm>
#include <cctype>
#include <unordered_map>
#include <vector>

namespace Rvelent {

    namespace {
        std::vector<AssetMetadata> s_Assets;
        std::unordered_map<uint64_t, size_t> s_IndexById;
    }

    uint64_t AssetManager::HashPath(const std::string& virtualPath) {
        return Hash::String(virtualPath);
    }

    AssetType AssetManager::ClassifyExtension(const std::filesystem::path& path) {
        std::string ext = path.extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        if (ext == ".rlevel") return AssetType::Level;
        if (ext == ".rmesh" || ext == ".gltf" || ext == ".glb" || ext == ".obj" || ext == ".fbx") return AssetType::Mesh;
        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga") return AssetType::Texture;
        if (ext == ".hlsl" || ext == ".glsl") return AssetType::Shader;
        return AssetType::Unknown;
    }

    void AssetManager::Refresh() {
        s_Assets.clear();
        s_IndexById.clear();

        std::error_code ec;
        for (const auto& mount : VFS::GetMounts()) {
            if (!std::filesystem::exists(mount.physicalRoot, ec)) {
                continue;
            }
            for (const auto& entry : std::filesystem::recursive_directory_iterator(mount.physicalRoot, ec)) {
                if (!entry.is_regular_file()) {
                    continue;
                }
                const auto& path = entry.path();
                const std::string vpath = VFS::ToVirtual(path);
                const uint64_t id = HashPath(vpath);

                s_IndexById[id] = s_Assets.size();
                s_Assets.push_back(AssetMetadata{
                    .id = id,
                    .type = ClassifyExtension(path),
                    .mountScheme = mount.scheme,
                    .name = path.filename().string(),
                    .virtualPath = vpath,
                    .physicalPath = path
                });
            }
        }

        RV_CORE_INFO("AssetManager indexed {} asset(s) across {} mount(s)", s_Assets.size(), VFS::GetMounts().size());
    }

    const std::vector<AssetMetadata>& AssetManager::GetAllAssets() {
        return s_Assets;
    }

    const AssetMetadata* AssetManager::FindById(uint64_t id) {
        if (const auto it = s_IndexById.find(id); it != s_IndexById.end()) {
            return &s_Assets[it->second];
        }
        return nullptr;
    }

}
