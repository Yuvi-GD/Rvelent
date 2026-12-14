#pragma once

#include <string_view>
#include "Runtime/Core/InterfaceId.h"
#include "Runtime/Core/Types.h"

namespace Rvelent {

    class Scene;

    /**
     * @brief Abstract Skeletal & Rigging Animation Interface (planned ozz-animation backend).
     */
    class IAnimationSystem {
    public:
        RV_INTERFACE_NAME(IAnimationSystem)
        virtual ~IAnimationSystem() = default;

        virtual Result<void> Initialize() = 0;
        virtual void Update(Scene& scene, float deltaTime) = 0;
        virtual void Shutdown() = 0;
        virtual std::string_view GetBackendName() const = 0;
    };

}
