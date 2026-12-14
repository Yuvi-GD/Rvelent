#pragma once

#include "Runtime/Core/InterfaceId.h"
#include "Runtime/Core/Types.h"

namespace Rvelent {

    class Scene;

    /**
     * @brief Abstract Physics Solver Interface (e.g. Jolt Physics).
     */
    class IPhysicsSystem {
    public:
        RV_INTERFACE_NAME(IPhysicsSystem)
        virtual ~IPhysicsSystem() = default;

        virtual Result<void> Initialize() = 0;
        virtual void Step(Scene& scene, float deltaTime) = 0;
        virtual void Shutdown() = 0;
    };

}
