#pragma once

#include "Audio/AudioTypes.h"
#include "Kernel/InterfaceId.h"
#include "Kernel/Types.h"

namespace Rvelent {

    /**
     * @brief Abstract Audio System Interface (planned SDL3 Audio backend).
     */
    class IAudioSystem {
    public:
        RV_INTERFACE_NAME(IAudioSystem)
        virtual ~IAudioSystem() = default;

        virtual Result<void> Initialize() = 0;
        virtual void Update() = 0;
        virtual void Shutdown() = 0;
    };

}
