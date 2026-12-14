#pragma once

#include <memory>
#include <string>
#include <vector>
#include <spdlog/spdlog.h>

namespace Rvelent {

    struct LogEntry {
        spdlog::level::level_enum level = spdlog::level::info;
        std::string message;
    };

    class Log {
    public:
        static void Init();
        static void Shutdown();

        static std::shared_ptr<spdlog::logger>& GetCoreLogger() { return s_CoreLogger; }
        static std::shared_ptr<spdlog::logger>& GetClientLogger() { return s_ClientLogger; }

        static std::vector<LogEntry> GetEntriesSnapshot();
        static void ClearEntries();

    private:
        static std::shared_ptr<spdlog::logger> s_CoreLogger;
        static std::shared_ptr<spdlog::logger> s_ClientLogger;
    };

}

#define RV_CORE_TRACE(...) ::Rvelent::Log::GetCoreLogger()->trace(__VA_ARGS__)
#define RV_CORE_INFO(...)  ::Rvelent::Log::GetCoreLogger()->info(__VA_ARGS__)
#define RV_CORE_WARN(...)  ::Rvelent::Log::GetCoreLogger()->warn(__VA_ARGS__)
#define RV_CORE_ERROR(...) ::Rvelent::Log::GetCoreLogger()->error(__VA_ARGS__)

#define RV_TRACE(...)      ::Rvelent::Log::GetClientLogger()->trace(__VA_ARGS__)
#define RV_INFO(...)       ::Rvelent::Log::GetClientLogger()->info(__VA_ARGS__)
#define RV_WARN(...)       ::Rvelent::Log::GetClientLogger()->warn(__VA_ARGS__)
#define RV_ERROR(...)      ::Rvelent::Log::GetClientLogger()->error(__VA_ARGS__)
