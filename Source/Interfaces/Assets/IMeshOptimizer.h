#pragma once

#include <string_view>
#include "Kernel/Types.h"
#include "Interfaces/Assets/MeshData.h"

namespace Rvelent {

    struct MeshOptimizeSettings {
        bool optimizeVertexCache = true;
        bool optimizeOverdraw = true;
        bool optimizeVertexFetch = true;
        float lodTargetRatio = 1.0f;
    };

    /**
     * @brief Abstract Mesh Optimization & LOD Processor Interface (planned meshoptimizer backend).
     */
    class IMeshOptimizer {
    public:
        virtual ~IMeshOptimizer() = default;

        virtual Result<MeshData> Process(const MeshData& source, const MeshOptimizeSettings& settings = {}) = 0;
        virtual std::string_view GetBackendName() const = 0;
    };

}
