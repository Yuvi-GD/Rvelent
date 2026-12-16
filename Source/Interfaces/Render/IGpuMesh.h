#pragma once

#include <cstdint>
#include <string_view>

namespace Rvelent {

    /**
     * @brief Abstract GPU Mesh Buffer Resource Interface.
     */
    class IGpuMesh {
    public:
        virtual ~IGpuMesh() = default;

        virtual uint32_t GetVertexCount() const = 0;
        virtual uint32_t GetIndexCount() const = 0;
        virtual bool IsValid() const = 0;
        virtual std::string_view GetDebugName() const = 0;
    };

}
