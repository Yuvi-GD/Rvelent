#pragma once

#include <cstdint>
#include <string_view>

#include "Runtime/Core/InterfaceId.h"

namespace Rvelent {

    /**
     * @brief Abstract CPU/GPU Telemetry Profiler Interface (planned Tracy backend).
     */
    class IProfiler {
    public:
        RV_INTERFACE_NAME(IProfiler)
        virtual ~IProfiler() = default;

        virtual void BeginFrame() = 0;
        virtual void EndFrame() = 0;
        virtual void BeginScope(const char* name) = 0;
        virtual void EndScope() = 0;
        virtual std::string_view GetBackendName() const = 0;
    };

    class ScopedProfileZone {
    public:
        ScopedProfileZone(IProfiler* profiler, const char* name) : m_Profiler(profiler) {
            if (m_Profiler) {
                m_Profiler->BeginScope(name);
            }
        }
        ~ScopedProfileZone() {
            if (m_Profiler) {
                m_Profiler->EndScope();
            }
        }
        ScopedProfileZone(const ScopedProfileZone&) = delete;
        ScopedProfileZone& operator=(const ScopedProfileZone&) = delete;

    private:
        IProfiler* m_Profiler = nullptr;
    };

}
