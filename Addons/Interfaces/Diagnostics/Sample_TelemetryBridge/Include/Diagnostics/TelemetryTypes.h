#pragma once

#include <string>

namespace Rvelent {

    /**
     * @brief Diagnostic metric forwarded through the optional telemetry bridge.
     */
    struct TelemetryMetricEvent {
        std::string name;
        double value = 0.0;
    };

} // namespace Rvelent
