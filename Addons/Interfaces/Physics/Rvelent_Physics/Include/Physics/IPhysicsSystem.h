#pragma once

#include "Physics/PhysicsTypes.h"
#include "Kernel/InterfaceId.h"
#include "Kernel/Types.h"

namespace Rvelent {

    class IWorldService;

    /**
     * @brief Abstract Physics Solver Interface (e.g. Jolt Physics).
     */
    class IPhysicsSystem {
    public:
        RV_INTERFACE_NAME(IPhysicsSystem)
        virtual ~IPhysicsSystem() = default;

        virtual Result<void> Initialize() = 0;
        virtual void Step(IWorldService& world, float deltaTime) = 0;
        virtual void Shutdown() = 0;
    };

}
