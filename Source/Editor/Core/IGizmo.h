#pragma once

#include <cstdint>
#include <glm/glm.hpp>

#include "Interfaces/Framework/IWorldService.h"

namespace Rvelent {

    enum class GizmoOperation : uint8_t {
        Translate = 0,
        Rotate,
        Scale
    };

    enum class GizmoSpace : uint8_t {
        Local = 0,
        World
    };

    /**
     * @brief Editor Viewport Transform Gizmo Interface.
     */
    class IGizmo {
    public:
        virtual ~IGizmo() = default;

        virtual void SetOperation(GizmoOperation op) = 0;
        virtual void SetSpace(GizmoSpace space) = 0;
        virtual GizmoOperation GetOperation() const = 0;
        virtual GizmoSpace GetSpace() const = 0;

        virtual bool Manipulate(
            IWorldService& world,
            EntityId target,
            const glm::mat4& viewMatrix,
            const glm::mat4& projMatrix,
            const glm::vec4& viewportRect) = 0;
    };

}
