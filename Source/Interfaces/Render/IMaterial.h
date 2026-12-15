#pragma once

#include <string_view>
#include <glm/glm.hpp>

namespace Rvelent {

    class ITexture;

    /**
     * @brief Abstract PBR Material Interface.
     */
    class IMaterial {
    public:
        virtual ~IMaterial() = default;

        virtual void SetBaseColor(const glm::vec4& color) = 0;
        virtual void SetMetallicRoughness(float metallic, float roughness) = 0;
        virtual void SetAlbedoTexture(const ITexture* texture) = 0;

        virtual const glm::vec4& GetBaseColor() const = 0;
        virtual float GetMetallic() const = 0;
        virtual float GetRoughness() const = 0;
        virtual std::string_view GetName() const = 0;
    };

}
