#pragma once

#include "Diagnostics/TelemetryTypes.h"
#include "Kernel/InterfaceId.h"

namespace Rvelent {

    /**
     * @brief Optional telemetry sink implemented by diagnostics modules.
     *
     * Consumers resolve it with ServiceRegistry::TryGet<ITelemetrySink>() and
     * keep local logging as the fallback when no implementation is registered.
     */
    class ITelemetrySink {
    public:
        RV_INTERFACE_NAME(ITelemetrySink)
        virtual ~ITelemetrySink() = default;

        virtual void RecordMetric(const TelemetryMetricEvent& metric) = 0;
    };

} // namespace Rvelent
