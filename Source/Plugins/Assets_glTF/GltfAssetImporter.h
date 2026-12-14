#pragma once

#include "Runtime/Interfaces/Assets/IAssetImporter.h"

namespace Rvelent {

    class GltfAssetImporter final : public IAssetImporter {
    public:
        bool CanImport(const std::filesystem::path& filePath) const override;
        Result<std::vector<ImportedSceneMesh>> ImportMeshes(const std::filesystem::path& filePath) override;
        std::string_view GetBackendName() const override { return "tinygltf"; }
    };

}
