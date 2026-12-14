#include "Plugins/Assets_glTF/GltfAssetImporter.h"
#include "Runtime/Core/Diagnostics/Log.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <glm/glm.hpp>

#include <nlohmann/json.hpp>
#define TINYGLTF_IMPLEMENTATION
#define TINYGLTF_NO_INCLUDE_JSON
#define STB_IMAGE_IMPLEMENTATION
#define TINYGLTF_NO_STB_IMAGE_WRITE
#include <tiny_gltf.h>

namespace Rvelent {

    Scope<IAssetImporter> IAssetImporter::CreateDefault() {
        return CreateScope<GltfAssetImporter>();
    }

    namespace {
        std::string LowerExt(const std::filesystem::path& p) {
            std::string ext = p.extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            return ext;
        }

        // Convert glTF Right-Handed Y-Up (x, y, z) to Rvelent Right-Handed Z-Up (x, -z, y)
        glm::vec3 ToZUp(float x, float y, float z) {
            return {x, -z, y};
        }

        template <typename T>
        T ReadTyped(const uint8_t* ptr) {
            T val{};
            std::memcpy(&val, ptr, sizeof(T));
            return val;
        }
    }

    bool GltfAssetImporter::CanImport(const std::filesystem::path& filePath) const {
        const auto ext = LowerExt(filePath);
        return ext == ".gltf" || ext == ".glb";
    }

    Result<std::vector<ImportedSceneMesh>> GltfAssetImporter::ImportMeshes(const std::filesystem::path& filePath) {
        if (!CanImport(filePath)) {
            return std::unexpected(Error{"Unsupported mesh extension: " + filePath.extension().string()});
        }

        tinygltf::Model model;
        tinygltf::TinyGLTF loader;
        std::string err;
        std::string warn;

        const std::string pathStr = filePath.string();
        const bool isBinary = (LowerExt(filePath) == ".glb");
        const bool ok = isBinary
            ? loader.LoadBinaryFromFile(&model, &err, &warn, pathStr)
            : loader.LoadASCIIFromFile(&model, &err, &warn, pathStr);

        if (!warn.empty()) {
            RV_CORE_WARN("glTF import warning ({}): {}", filePath.filename().string(), warn);
        }
        if (!ok) {
            return std::unexpected(Error{"glTF load failed: " + err});
        }

        std::vector<ImportedSceneMesh> output;
        for (size_t meshIdx = 0; meshIdx < model.meshes.size(); ++meshIdx) {
            const auto& mesh = model.meshes[meshIdx];
            MeshData combined;

            for (const auto& prim : mesh.primitives) {
                if (prim.mode != TINYGLTF_MODE_TRIANGLES && prim.mode != -1) {
                    continue;
                }
                const auto posIt = prim.attributes.find("POSITION");
                if (posIt == prim.attributes.end()) {
                    continue;
                }

                const auto& posAcc = model.accessors[posIt->second];
                if (posAcc.bufferView < 0 || posAcc.componentType != TINYGLTF_COMPONENT_TYPE_FLOAT || posAcc.type != TINYGLTF_TYPE_VEC3) {
                    continue;
                }
                const auto& posView = model.bufferViews[posAcc.bufferView];
                const auto& posBuf = model.buffers[posView.buffer];
                const size_t posStride = posView.byteStride > 0 ? posView.byteStride : sizeof(float) * 3;
                const uint8_t* posBase = posBuf.data.data() + posView.byteOffset + posAcc.byteOffset;

                const uint8_t* normBase = nullptr;
                size_t normStride = 0;
                if (const auto nIt = prim.attributes.find("NORMAL"); nIt != prim.attributes.end()) {
                    const auto& nAcc = model.accessors[nIt->second];
                    if (nAcc.bufferView >= 0 && nAcc.componentType == TINYGLTF_COMPONENT_TYPE_FLOAT && nAcc.type == TINYGLTF_TYPE_VEC3) {
                        const auto& nView = model.bufferViews[nAcc.bufferView];
                        const auto& nBuf = model.buffers[nView.buffer];
                        normStride = nView.byteStride > 0 ? nView.byteStride : sizeof(float) * 3;
                        normBase = nBuf.data.data() + nView.byteOffset + nAcc.byteOffset;
                    }
                }

                const uint32_t baseVertex = static_cast<uint32_t>(combined.vertices.size());
                for (size_t v = 0; v < posAcc.count; ++v) {
                    const float* p = reinterpret_cast<const float*>(posBase + v * posStride);
                    Vertex vert;
                    vert.position = ToZUp(p[0], p[1], p[2]);
                    if (normBase) {
                        const float* n = reinterpret_cast<const float*>(normBase + v * normStride);
                        vert.normal = glm::normalize(ToZUp(n[0], n[1], n[2]));
                    } else {
                        vert.normal = {0.0f, 0.0f, 1.0f};
                    }
                    vert.color = {1.0f, 1.0f, 1.0f, 1.0f};
                    combined.vertices.push_back(vert);
                }

                if (prim.indices >= 0) {
                    const auto& idxAcc = model.accessors[prim.indices];
                    if (idxAcc.bufferView >= 0) {
                        const auto& idxView = model.bufferViews[idxAcc.bufferView];
                        const auto& idxBuf = model.buffers[idxView.buffer];
                        const uint8_t* idxPtr = idxBuf.data.data() + idxView.byteOffset + idxAcc.byteOffset;

                        for (size_t i = 0; i < idxAcc.count; ++i) {
                            uint32_t idxVal = 0;
                            if (idxAcc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT) {
                                const size_t stride = idxView.byteStride > 0 ? idxView.byteStride : sizeof(uint32_t);
                                idxVal = ReadTyped<uint32_t>(idxPtr + i * stride);
                            } else if (idxAcc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
                                const size_t stride = idxView.byteStride > 0 ? idxView.byteStride : sizeof(uint16_t);
                                idxVal = ReadTyped<uint16_t>(idxPtr + i * stride);
                            } else if (idxAcc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
                                const size_t stride = idxView.byteStride > 0 ? idxView.byteStride : sizeof(uint8_t);
                                idxVal = ReadTyped<uint8_t>(idxPtr + i * stride);
                            }
                            combined.indices.push_back(baseVertex + idxVal);
                        }
                    }
                } else {
                    for (uint32_t i = 0; i < static_cast<uint32_t>(posAcc.count); ++i) {
                        combined.indices.push_back(baseVertex + i);
                    }
                }
            }

            if (!combined.vertices.empty() && !combined.indices.empty()) {
                output.push_back(ImportedSceneMesh{
                    .name = mesh.name.empty() ? (filePath.stem().string() + "_" + std::to_string(meshIdx)) : mesh.name,
                    .mesh = std::move(combined),
                });
            }
        }

        if (output.empty()) {
            return std::unexpected(Error{"No valid triangle meshes found in " + filePath.filename().string()});
        }

        RV_CORE_INFO("Imported {} glTF mesh(es) from {}", output.size(), filePath.filename().string());
        return output;
    }

}
