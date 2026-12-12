#include "Runtime/Core/Log.h"

#include <spdlog/sinks/stdout_color_sinks.h>

namespace Rvelent {

    std::shared_ptr<spdlog::logger> Log::s_CoreLogger;
    std::shared_ptr<spdlog::logger> Log::s_ClientLogger;

    void Log::Init() {
        spdlog::set_pattern("%^[%T] [%n] %v%$");

        s_CoreLogger = spdlog::stdout_color_mt("RVELENT");
        s_CoreLogger->set_level(spdlog::level::trace);
        s_CoreLogger->flush_on(spdlog::level::trace);

        s_ClientLogger = spdlog::stdout_color_mt("APP");
        s_ClientLogger->set_level(spdlog::level::trace);
        s_ClientLogger->flush_on(spdlog::level::trace);
    }

    void Log::Shutdown() {
        s_ClientLogger.reset();
        s_CoreLogger.reset();
        spdlog::shutdown();
    }

}
