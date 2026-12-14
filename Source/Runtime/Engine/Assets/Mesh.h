#pragma once

#include <cstdint>
#include <string_view>
#include <vector>
#include <glm/glm.hpp>

namespace Rvelent {

    enum class MeshType : uint8_t {
        Static = 0,
        Dynamic,
        Skeletal
    };

    enum class MeshPreset : uint8_t {
        Cube = 0,
        Sphere,
        Torus,
        Cone,
        Plane
    };

    struct Vertex {
        glm::vec3 position{0.0f};
        glm::vec3 normal{0.0f, 1.0f, 0.0f};
        glm::vec4 color{1.0f};
    };

    struct MeshData {
        std::vector<Vertex> vertices;
        std::vector<uint32_t> indices;
        MeshType type = MeshType::Static;
    };

    class MeshGenerator {
    public:
        static MeshData CreatePreset(MeshPreset preset);
        static MeshData CreateCube();
        static MeshData CreateSphere(uint32_t stacks = 24, uint32_t slices = 36);
        static MeshData CreateTorus(uint32_t majorSegs = 48, uint32_t minorSegs = 24);
        static MeshData CreateCone(uint32_t slices = 32);
        static MeshData CreatePlane(float size = 2.0f);

        static constexpr std::string_view PresetName(MeshPreset preset) {
            switch (preset) {
                case MeshPreset::Cube:   return "Cube";
                case MeshPreset::Sphere: return "Sphere";
                case MeshPreset::Torus:  return "Torus";
                case MeshPreset::Cone:   return "Cone";
                case MeshPreset::Plane:  return "Plane";
            }
            return "Unknown";
        }
    };

}
