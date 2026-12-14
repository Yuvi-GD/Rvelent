#include "Plugins/Assets_glTF/GltfAssetImporter.h"
#include "Runtime/Core/Diagnostics/Log.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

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

        // Convert glTF/OBJ Right-Handed Y-Up (x, y, z) to Rvelent Right-Handed Z-Up (x, -z, y)
        glm::vec3 ToZUp(float x, float y, float z) {
            return {x, -z, y};
        }

        template <typename T>
        T ReadTyped(const uint8_t* ptr) {
            T val{};
            std::memcpy(&val, ptr, sizeof(T));
            return val;
        }

        glm::mat4 ComputeNodeLocalMatrix(const tinygltf::Node& node) {
            if (node.matrix.size() == 16) {
                glm::mat4 m(1.0f);
                for (int c = 0; c < 4; ++c) {
                    for (int r = 0; r < 4; ++r) {
                        m[c][r] = static_cast<float>(node.matrix[c * 4 + r]);
                    }
                }
                return m;
            }
            glm::mat4 m(1.0f);
            if (node.translation.size() == 3) {
                m = glm::translate(m, glm::vec3(
                    static_cast<float>(node.translation[0]),
                    static_cast<float>(node.translation[1]),
                    static_cast<float>(node.translation[2])));
            }
            if (node.rotation.size() == 4) {
                const glm::quat q(
                    static_cast<float>(node.rotation[3]),
                    static_cast<float>(node.rotation[0]),
                    static_cast<float>(node.rotation[1]),
                    static_cast<float>(node.rotation[2]));
                m *= glm::mat4_cast(q);
            }
            if (node.scale.size() == 3) {
                m = glm::scale(m, glm::vec3(
                    static_cast<float>(node.scale[0]),
                    static_cast<float>(node.scale[1]),
                    static_cast<float>(node.scale[2])));
            }
            return m;
        }

        void AppendGltfMesh(const tinygltf::Model& model, int meshIndex, const glm::mat4& worldYUp, MeshData& combined) {
            if (meshIndex < 0 || meshIndex >= static_cast<int>(model.meshes.size())) {
                return;
            }
            const auto& mesh = model.meshes[meshIndex];
            const glm::mat3 normalMat = glm::transpose(glm::inverse(glm::mat3(worldYUp)));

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
                    const glm::vec4 wp = worldYUp * glm::vec4(p[0], p[1], p[2], 1.0f);
                    Vertex vert;
                    vert.position = ToZUp(wp.x, wp.y, wp.z);
                    if (normBase) {
                        const float* n = reinterpret_cast<const float*>(normBase + v * normStride);
                        const glm::vec3 wn = normalMat * glm::vec3(n[0], n[1], n[2]);
                        const float len = glm::length(wn);
                        const glm::vec3 unit = len > 1e-6f ? (wn / len) : glm::vec3(0.0f, 1.0f, 0.0f);
                        vert.normal = glm::normalize(ToZUp(unit.x, unit.y, unit.z));
                    } else {
                        vert.normal = {0.0f, 0.0f, 1.0f};
                    }
                    vert.color = {1.0f, 1.0f, 1.0f, 1.0f};
                    combined.vertices.push_back(vert);
                }

                const size_t startIndex = combined.indices.size();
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

                // Synthesize flat normals when source mesh omitted them
                if (!normBase) {
                    for (size_t i = startIndex; i + 2 < combined.indices.size(); i += 3) {
                        Vertex& v0 = combined.vertices[combined.indices[i]];
                        Vertex& v1 = combined.vertices[combined.indices[i + 1]];
                        Vertex& v2 = combined.vertices[combined.indices[i + 2]];
                        const glm::vec3 n = glm::cross(v1.position - v0.position, v2.position - v0.position);
                        const float len = glm::length(n);
                        if (len > 1e-6f) {
                            const glm::vec3 un = n / len;
                            v0.normal = un;
                            v1.normal = un;
                            v2.normal = un;
                        }
                    }
                }
            }
        }

        void TraverseNode(const tinygltf::Model& model, int nodeIdx, const glm::mat4& parentWorld, MeshData& combined) {
            if (nodeIdx < 0 || nodeIdx >= static_cast<int>(model.nodes.size())) {
                return;
            }
            const auto& node = model.nodes[nodeIdx];
            const glm::mat4 world = parentWorld * ComputeNodeLocalMatrix(node);
            if (node.mesh >= 0) {
                AppendGltfMesh(model, node.mesh, world, combined);
            }
            for (int child : node.children) {
                TraverseNode(model, child, world, combined);
            }
        }

        Result<std::vector<ImportedSceneMesh>> ImportObjFile(const std::filesystem::path& filePath) {
            std::ifstream in(filePath);
            if (!in) {
                return std::unexpected(Error{"Cannot open OBJ file: " + filePath.string()});
            }

            std::vector<glm::vec3> positions;
            std::vector<glm::vec3> normals;
            MeshData mesh;

            std::string line;
            while (std::getline(in, line)) {
                if (line.empty() || line[0] == '#') {
                    continue;
                }
                std::istringstream ss(line);
                std::string tok;
                ss >> tok;
                if (tok == "v") {
                    float x = 0.0f, y = 0.0f, z = 0.0f;
                    ss >> x >> y >> z;
                    positions.push_back(ToZUp(x, y, z));
                } else if (tok == "vn") {
                    float x = 0.0f, y = 1.0f, z = 0.0f;
                    ss >> x >> y >> z;
                    const glm::vec3 n = ToZUp(x, y, z);
                    const float len = glm::length(n);
                    normals.push_back(len > 1e-6f ? (n / len) : glm::vec3(0.0f, 0.0f, 1.0f));
                } else if (tok == "f") {
                    std::vector<Vertex> poly;
                    std::string corner;
                    bool hadNormals = true;
                    while (ss >> corner) {
                        int vIdx = 0;
                        int vnIdx = 0;
                        const size_t s1 = corner.find('/');
                        if (s1 == std::string::npos) {
                            vIdx = std::stoi(corner);
                        } else {
                            vIdx = std::stoi(corner.substr(0, s1));
                            const size_t s2 = corner.find('/', s1 + 1);
                            if (s2 != std::string::npos && s2 + 1 < corner.size()) {
                                vnIdx = std::stoi(corner.substr(s2 + 1));
                            }
                        }
                        if (vIdx < 0) vIdx = static_cast<int>(positions.size()) + vIdx + 1;
                        if (vnIdx < 0) vnIdx = static_cast<int>(normals.size()) + vnIdx + 1;
                        if (vIdx < 1 || vIdx > static_cast<int>(positions.size())) {
                            continue;
                        }
                        Vertex vert;
                        vert.position = positions[vIdx - 1];
                        if (vnIdx >= 1 && vnIdx <= static_cast<int>(normals.size())) {
                            vert.normal = normals[vnIdx - 1];
                        } else {
                            hadNormals = false;
                            vert.normal = {0.0f, 0.0f, 1.0f};
                        }
                        vert.color = {1.0f, 1.0f, 1.0f, 1.0f};
                        poly.push_back(vert);
                    }
                    if (poly.size() >= 3) {
                        for (size_t i = 1; i + 1 < poly.size(); ++i) {
                            Vertex a = poly[0];
                            Vertex b = poly[i];
                            Vertex c = poly[i + 1];
                            if (!hadNormals) {
                                const glm::vec3 n = glm::cross(b.position - a.position, c.position - a.position);
                                const float len = glm::length(n);
                                const glm::vec3 un = len > 1e-6f ? (n / len) : glm::vec3(0.0f, 0.0f, 1.0f);
                                a.normal = b.normal = c.normal = un;
                            }
                            const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
                            mesh.vertices.push_back(a);
                            mesh.vertices.push_back(b);
                            mesh.vertices.push_back(c);
                            mesh.indices.push_back(base);
                            mesh.indices.push_back(base + 1);
                            mesh.indices.push_back(base + 2);
                        }
                    }
                }
            }

            if (mesh.vertices.empty() || mesh.indices.empty()) {
                return std::unexpected(Error{"No valid triangles found in OBJ: " + filePath.filename().string()});
            }

            std::vector<ImportedSceneMesh> output;
            output.push_back(ImportedSceneMesh{
                .name = filePath.stem().string(),
                .mesh = std::move(mesh),
            });
            RV_CORE_INFO("Imported OBJ mesh '{}' ({} vertices)", filePath.filename().string(), output[0].mesh.vertices.size());
            return output;
        }
    }

    bool GltfAssetImporter::CanImport(const std::filesystem::path& filePath) const {
        const auto ext = LowerExt(filePath);
        return ext == ".gltf" || ext == ".glb" || ext == ".obj";
    }

    Result<std::vector<ImportedSceneMesh>> GltfAssetImporter::ImportMeshes(const std::filesystem::path& filePath) {
        if (!CanImport(filePath)) {
            return std::unexpected(Error{"Unsupported mesh extension: " + filePath.extension().string()});
        }

        const auto ext = LowerExt(filePath);
        if (ext == ".obj") {
            return ImportObjFile(filePath);
        }

        tinygltf::Model model;
        tinygltf::TinyGLTF loader;
        std::string err;
        std::string warn;

        std::error_code canonEc;
        const auto canonPath = std::filesystem::weakly_canonical(filePath, canonEc);
        const std::string pathStr = (!canonEc && !canonPath.empty()) ? canonPath.generic_string() : filePath.generic_string();
        const bool isBinary = (ext == ".glb");
        const bool ok = isBinary
            ? loader.LoadBinaryFromFile(&model, &err, &warn, pathStr)
            : loader.LoadASCIIFromFile(&model, &err, &warn, pathStr);

        if (!warn.empty()) {
            RV_CORE_WARN("glTF import warning ({}): {}", filePath.filename().string(), warn);
        }
        if (!ok) {
            return std::unexpected(Error{"glTF load failed: " + err});
        }

        MeshData combined;
        if (!model.scenes.empty()) {
            const int sceneIdx = (model.defaultScene >= 0 && model.defaultScene < static_cast<int>(model.scenes.size()))
                ? model.defaultScene
                : 0;
            for (int rootNode : model.scenes[sceneIdx].nodes) {
                TraverseNode(model, rootNode, glm::mat4(1.0f), combined);
            }
        }
        if (combined.vertices.empty()) {
            for (int m = 0; m < static_cast<int>(model.meshes.size()); ++m) {
                AppendGltfMesh(model, m, glm::mat4(1.0f), combined);
            }
        }

        if (combined.vertices.empty() || combined.indices.empty()) {
            return std::unexpected(Error{"No valid triangle meshes found in " + filePath.filename().string()});
        }

        std::vector<ImportedSceneMesh> output;
        output.push_back(ImportedSceneMesh{
            .name = filePath.stem().string(),
            .mesh = std::move(combined),
        });
        RV_CORE_INFO("Imported glTF scene '{}' ({} vertices, {} triangles)",
                     filePath.filename().string(),
                     output[0].mesh.vertices.size(),
                     output[0].mesh.indices.size() / 3);
        return output;
    }

}
