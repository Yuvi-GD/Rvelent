#pragma once

#include "Interfaces/Assets/MeshData.h"

namespace Rvelent {

    class MeshGenerator {
    public:
        static MeshData CreatePreset(MeshPreset preset);
        static MeshData CreateCube();
        static MeshData CreateSphere(uint32_t stacks = 24, uint32_t slices = 36);
        static MeshData CreateTorus(uint32_t majorSegs = 48, uint32_t minorSegs = 24);
        static MeshData CreateCone(uint32_t slices = 32);
        static MeshData CreatePlane(float size = 2.0f);

        static constexpr std::string_view PresetName(MeshPreset preset) {
            return MeshPresetName(preset);
        }
    };

}
