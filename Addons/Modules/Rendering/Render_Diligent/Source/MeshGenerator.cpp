#include "Addons/Modules/Rendering/Render_Diligent/Source/MeshGenerator.h"

#include <cmath>
#include <glm/gtc/constants.hpp>

namespace Rvelent {

    MeshData MeshGenerator::CreatePreset(MeshPreset preset) {
        switch (preset) {
            case MeshPreset::Cube:   return CreateCube();
            case MeshPreset::Sphere: return CreateSphere();
            case MeshPreset::Torus:  return CreateTorus();
            case MeshPreset::Cone:   return CreateCone();
            case MeshPreset::Plane:  return CreatePlane();
        }
        return CreateCube();
    }

    MeshData MeshGenerator::CreateCube() {
        MeshData data;
        // Outward CCW winding: cross(u, v) == n in Right-Handed Z-Up
        struct Face { glm::vec3 n, u, v; };
        const Face faces[] = {
            {{ 0,  0,  1}, { 1,  0,  0}, {0,  1,  0}}, // +Z Top
            {{ 0,  0, -1}, {-1,  0,  0}, {0,  1,  0}}, // -Z Bottom
            {{ 1,  0,  0}, { 0,  1,  0}, {0,  0,  1}}, // +X Right
            {{-1,  0,  0}, { 0, -1,  0}, {0,  0,  1}}, // -X Left
            {{ 0,  1,  0}, {-1,  0,  0}, {0,  0,  1}}, // +Y Forward
            {{ 0, -1,  0}, { 1,  0,  0}, {0,  0,  1}}, // -Y Back
        };

        for (const auto& f : faces) {
            const uint32_t base = static_cast<uint32_t>(data.vertices.size());
            data.vertices.push_back({(f.n - f.u - f.v) * 0.5f, f.n, glm::vec4(1.0f)});
            data.vertices.push_back({(f.n + f.u - f.v) * 0.5f, f.n, glm::vec4(1.0f)});
            data.vertices.push_back({(f.n + f.u + f.v) * 0.5f, f.n, glm::vec4(1.0f)});
            data.vertices.push_back({(f.n - f.u + f.v) * 0.5f, f.n, glm::vec4(1.0f)});
            data.indices.insert(data.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
        }
        return data;
    }

    MeshData MeshGenerator::CreateSphere(uint32_t stacks, uint32_t slices) {
        MeshData data;
        constexpr float radius = 0.65f;

        // Z-Up sphere: poles along +/-Z
        for (uint32_t i = 0; i <= stacks; ++i) {
            const float phi = static_cast<float>(i) / stacks * glm::pi<float>();
            const float sp = std::sin(phi);
            const float cp = std::cos(phi);

            for (uint32_t j = 0; j <= slices; ++j) {
                const float theta = static_cast<float>(j) / slices * glm::two_pi<float>();
                const glm::vec3 n{sp * std::cos(theta), sp * std::sin(theta), cp};
                data.vertices.push_back({n * radius, n, glm::vec4(1.0f)});
            }
        }

        for (uint32_t i = 0; i < stacks; ++i) {
            for (uint32_t j = 0; j < slices; ++j) {
                const uint32_t a = i * (slices + 1) + j;
                const uint32_t b = (i + 1) * (slices + 1) + j;
                const uint32_t c = (i + 1) * (slices + 1) + (j + 1);
                const uint32_t d = i * (slices + 1) + (j + 1);
                data.indices.insert(data.indices.end(), {a, b, d, b, c, d});
            }
        }
        return data;
    }

    MeshData MeshGenerator::CreateTorus(uint32_t majorSegs, uint32_t minorSegs) {
        MeshData data;
        constexpr float majorR = 0.85f;
        constexpr float minorR = 0.30f;

        // Z-Up torus: major ring lies flat on the XY ground plane
        for (uint32_t i = 0; i <= majorSegs; ++i) {
            const float u = static_cast<float>(i) / majorSegs * glm::two_pi<float>();
            const float cu = std::cos(u);
            const float su = std::sin(u);

            for (uint32_t j = 0; j <= minorSegs; ++j) {
                const float v = static_cast<float>(j) / minorSegs * glm::two_pi<float>();
                const float cv = std::cos(v);
                const float sv = std::sin(v);

                const glm::vec3 pos{(majorR + minorR * cv) * cu, (majorR + minorR * cv) * su, minorR * sv};
                const glm::vec3 n = glm::normalize(glm::vec3{cv * cu, cv * su, sv});
                data.vertices.push_back({pos, n, glm::vec4(1.0f)});
            }
        }

        for (uint32_t i = 0; i < majorSegs; ++i) {
            for (uint32_t j = 0; j < minorSegs; ++j) {
                const uint32_t a = i * (minorSegs + 1) + j;
                const uint32_t b = (i + 1) * (minorSegs + 1) + j;
                const uint32_t c = (i + 1) * (minorSegs + 1) + (j + 1);
                const uint32_t d = i * (minorSegs + 1) + (j + 1);
                data.indices.insert(data.indices.end(), {a, b, d, b, c, d});
            }
        }
        return data;
    }

    MeshData MeshGenerator::CreateCone(uint32_t slices) {
        MeshData data;
        constexpr float radius = 0.6f;
        constexpr float halfH = 0.65f;

        // Z-Up cone: apex at +Z, base at -Z
        const uint32_t apexIdx = 0;
        data.vertices.push_back({{0.0f, 0.0f, halfH}, {0.0f, 0.0f, 1.0f}, glm::vec4(1.0f)});

        const float slope = radius / (2.0f * halfH);
        for (uint32_t i = 0; i <= slices; ++i) {
            const float a = static_cast<float>(i) / slices * glm::two_pi<float>();
            const float ca = std::cos(a);
            const float sa = std::sin(a);
            const glm::vec3 n = glm::normalize(glm::vec3{ca, sa, slope});
            data.vertices.push_back({{ca * radius, sa * radius, -halfH}, n, glm::vec4(1.0f)});
        }

        for (uint32_t i = 1; i <= slices; ++i) {
            data.indices.insert(data.indices.end(), {apexIdx, i, i + 1});
        }

        const uint32_t baseCenter = static_cast<uint32_t>(data.vertices.size());
        data.vertices.push_back({{0.0f, 0.0f, -halfH}, {0.0f, 0.0f, -1.0f}, glm::vec4(1.0f)});
        for (uint32_t i = 0; i <= slices; ++i) {
            const float a = static_cast<float>(i) / slices * glm::two_pi<float>();
            data.vertices.push_back({{std::cos(a) * radius, std::sin(a) * radius, -halfH}, {0.0f, 0.0f, -1.0f}, glm::vec4(1.0f)});
        }
        for (uint32_t i = 1; i <= slices; ++i) {
            data.indices.insert(data.indices.end(), {baseCenter, baseCenter + i + 1, baseCenter + i});
        }
        return data;
    }

    MeshData MeshGenerator::CreatePlane(float size) {
        MeshData data;
        const float h = size * 0.5f;
        // Z-Up ground plane on XY (Z = 0) with outward +Z normal and CCW winding
        data.vertices = {
            {{-h, -h, 0.0f}, {0.0f, 0.0f, 1.0f}, glm::vec4(1.0f)},
            {{+h, -h, 0.0f}, {0.0f, 0.0f, 1.0f}, glm::vec4(1.0f)},
            {{+h, +h, 0.0f}, {0.0f, 0.0f, 1.0f}, glm::vec4(1.0f)},
            {{-h, +h, 0.0f}, {0.0f, 0.0f, 1.0f}, glm::vec4(1.0f)},
        };
        data.indices = {0, 1, 2, 0, 2, 3};
        return data;
    }

}
