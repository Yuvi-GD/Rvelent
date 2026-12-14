#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "Runtime/Core/InterfaceId.h"
#include "Runtime/Core/Types.h"
#include "Runtime/Engine/Assets/Mesh.h"

namespace Rvelent {

    struct ImportedSceneMesh {
        std::string name;
        MeshData mesh;
    };

    /**
     * @brief Abstract 3D Asset Importer Interface (glTF 2.0 standard target).
     */
    class IAssetImporter {
    public:
        RV_INTERFACE_NAME(IAssetImporter)
        virtual ~IAssetImporter() = default;

        virtual bool CanImport(const std::filesystem::path& filePath) const = 0;
        virtual Result<std::vector<ImportedSceneMesh>> ImportMeshes(const std::filesystem::path& filePath) = 0;
        virtual std::string_view GetBackendName() const = 0;
    };

}
