#include "Runtime/Core/Diagnostics/Log.h"

#include <deque>
#include <filesystem>
#include <mutex>
#include <spdlog/sinks/base_sink.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

namespace Rvelent {

    namespace {
        class RingBufferSink final : public spdlog::sinks::base_sink<std::mutex> {
        public:
            std::vector<LogEntry> Snapshot() {
                std::lock_guard lock(mutex_);
                return {m_Entries.begin(), m_Entries.end()};
            }

            void Clear() {
                std::lock_guard lock(mutex_);
                m_Entries.clear();
            }

        protected:
            void sink_it_(const spdlog::details::log_msg& msg) override {
                spdlog::memory_buf_t formatted;
                formatter_->format(msg, formatted);

                std::string text(formatted.data(), formatted.size());
                while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
                    text.pop_back();
                }

                constexpr size_t kMaxEntries = 512;
                if (m_Entries.size() >= kMaxEntries) {
                    m_Entries.pop_front();
                }
                m_Entries.push_back(LogEntry{
                    .level = msg.level,
                    .message = std::move(text),
                });
            }

            void flush_() override {}

        private:
            std::deque<LogEntry> m_Entries;
        };

        std::shared_ptr<RingBufferSink> s_RingSink;
        std::shared_ptr<spdlog::logger> s_CoreLogger;
        std::shared_ptr<spdlog::logger> s_ClientLogger;
    }

    std::shared_ptr<spdlog::logger>& Log::GetCoreLogger() { return s_CoreLogger; }
    std::shared_ptr<spdlog::logger>& Log::GetClientLogger() { return s_ClientLogger; }

    void Log::Init() {
        auto stdoutSink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
        stdoutSink->set_pattern("%^[%T] [%n] %v%$");

        s_RingSink = std::make_shared<RingBufferSink>();
        s_RingSink->set_pattern("[%T] [%n] %v");

        std::vector<spdlog::sink_ptr> sinks{stdoutSink, s_RingSink};
        try {
            std::error_code ec;
            std::filesystem::create_directories("Logs", ec);
            auto fileSink = std::make_shared<spdlog::sinks::basic_file_sink_mt>("Logs/Rvelent.log", true);
            fileSink->set_pattern("[%Y-%m-%d %T] [%n] [%l] %v");
            sinks.push_back(std::move(fileSink));
        } catch (...) {}

        s_CoreLogger = std::make_shared<spdlog::logger>("RVELENT", sinks.begin(), sinks.end());
        s_CoreLogger->set_level(spdlog::level::trace);
        s_CoreLogger->flush_on(spdlog::level::trace);
        spdlog::register_logger(s_CoreLogger);

        s_ClientLogger = std::make_shared<spdlog::logger>("APP", sinks.begin(), sinks.end());
        s_ClientLogger->set_level(spdlog::level::trace);
        s_ClientLogger->flush_on(spdlog::level::trace);
        spdlog::register_logger(s_ClientLogger);
    }

    void Log::Shutdown() {
        s_ClientLogger.reset();
        s_CoreLogger.reset();
        s_RingSink.reset();
        spdlog::shutdown();
    }

    std::vector<LogEntry> Log::GetEntriesSnapshot() {
        if (!s_RingSink) {
            return {};
        }
        return s_RingSink->Snapshot();
    }

    void Log::ClearEntries() {
        if (s_RingSink) {
            s_RingSink->Clear();
        }
    }

}
