#pragma once

#include <cstdint>
#include <string_view>

namespace Rvelent {

    enum class TextureFormat : uint8_t {
        RGBA8_UNORM = 0,
        RGBA8_SRGB,
        RGBA16_FLOAT,
        D32_FLOAT
    };

    /**
     * @brief Abstract GPU Texture Resource Interface.
     */
    class ITexture {
    public:
        virtual ~ITexture() = default;

        virtual uint32_t GetWidth() const = 0;
        virtual uint32_t GetHeight() const = 0;
        virtual TextureFormat GetFormat() const = 0;
        virtual std::string_view GetDebugName() const = 0;
        virtual void* GetNativeShaderResourceView() const = 0;
    };

}
