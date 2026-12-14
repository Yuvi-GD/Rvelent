#pragma once

#include "Runtime/Core/Types.h"

namespace Rvelent {

    /**
     * @brief Abstract Audio System Interface (planned SDL3 Audio backend).
     */
    class IAudioSystem {
    public:
        virtual ~IAudioSystem() = default;

        virtual Result<void> Initialize() = 0;
        virtual void Update() = 0;
        virtual void Shutdown() = 0;
    };

}
