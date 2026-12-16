#pragma once

#include <cstdint>
#include <functional>
#include <string_view>

#include <glm/glm.hpp>

#include "Kernel/InterfaceId.h"

namespace Rvelent {

    struct RenderFrameStats {
        uint32_t meshCount = 0;
        uint32_t triangleCount = 0;
        uint32_t debugLineCount = 0;
    };

    /**
     * @brief Backend-safe access to the Diligent rendering stack without Diligent headers.
     *
     * Resolve with ServiceRegistry::TryGet<IRenderDiligentService>(); the service is only
     * present while Render_Diligent is an active module, so consumers (including headless
     * frameworks) can treat rendering as an optional capability.
     */
    class IRenderDiligentService {
    public:
        RV_INTERFACE_NAME(IRenderDiligentService)
        using CustomPassCallback = std::function<void()>;

        virtual ~IRenderDiligentService() = default;

        virtual void DrawLine(const glm::vec3& start, const glm::vec3& end, const glm::vec4& color) = 0;
        virtual void DrawBox(const glm::vec3& center, const glm::vec3& halfExtents,
                             const glm::vec4& color, const glm::mat4& worldTransform = glm::mat4(1.0f)) = 0;
        virtual void DrawWireSphere(const glm::vec3& center, float radius,
                                    const glm::vec4& color, int segments = 16) = 0;

        virtual void RegisterCustomPass(std::string_view passId, CustomPassCallback callback) = 0;
        virtual void UnregisterCustomPass(std::string_view passId) = 0;

        virtual RenderFrameStats GetLastFrameStats() const = 0;
    };

}
