#pragma once

#include <string_view>
#include "Kernel/InterfaceId.h"
#include "Kernel/Types.h"
#include "Navigation/NavigationTypes.h"

namespace Rvelent {

    class Scene;

    /**
     * @brief Abstract AI Pathfinding & NavMesh Interface (planned RecastNavigation backend).
     */
    class INavigationSystem {
    public:
        RV_INTERFACE_NAME(INavigationSystem)
        virtual ~INavigationSystem() = default;

        virtual Result<void> Initialize() = 0;
        virtual void RebuildNavMesh(const Scene& scene) = 0;
        virtual void Update(Scene& scene, float deltaTime) = 0;
        virtual void Shutdown() = 0;
        virtual std::string_view GetBackendName() const = 0;
    };

}
