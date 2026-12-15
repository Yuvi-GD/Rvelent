#include "Runtime/Core/Diagnostics/CrashGuard.h"

#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

#include "Runtime/Core/Diagnostics/Log.h"

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
#endif

namespace Rvelent {

    namespace {
        std::string s_RoleLabel = "Unknown";
        std::string s_ActiveAddon;
        std::string s_PreviousCrashedAddon;
        bool s_HandlersInstalled = false;

        std::filesystem::path GetBootLockPath() {
            return std::filesystem::path("Logs") / "BootState.lock";
        }

        void WriteLockFile() {
            std::error_code ec;
            std::filesystem::create_directories("Logs", ec);
            nlohmann::json j{
                {"role", s_RoleLabel},
                {"activeAddon", s_ActiveAddon}
            };
            if (std::ofstream out(GetBootLockPath(), std::ios::binary | std::ios::trunc); out) {
                out << j.dump(2);
                out.flush();
            }
        }

        void WriteCrashReport(const char* reason) {
            std::error_code ec;
            std::filesystem::create_directories("Logs", ec);
            if (FILE* f = std::fopen("Logs/CrashReport.log", "wb")) {
                std::fprintf(f, "Rvelent Crash Report\nReason: %s\nRole: %s\nActiveAddon: %s\n",
                             reason ? reason : "Unknown",
                             s_RoleLabel.c_str(),
                             s_ActiveAddon.empty() ? "(Kernel)" : s_ActiveAddon.c_str());
                std::fclose(f);
            }
            if (Log::GetCoreLogger()) {
                Log::GetCoreLogger()->critical("Crash detected ({}) while activeAddon='{}'",
                                               reason ? reason : "Unknown",
                                               s_ActiveAddon.empty() ? "(Kernel)" : s_ActiveAddon);
                Log::GetCoreLogger()->flush();
            }
        }

        void SignalHandler(int sig) {
            const char* name = "Signal";
            if (sig == SIGSEGV) name = "SIGSEGV";
            else if (sig == SIGABRT) name = "SIGABRT";
            else if (sig == SIGILL)  name = "SIGILL";
            else if (sig == SIGFPE)  name = "SIGFPE";
            WriteCrashReport(name);
            std::signal(sig, SIG_DFL);
            std::raise(sig);
        }

#if defined(_WIN32)
        LONG WINAPI WinUnhandledFilter(EXCEPTION_POINTERS* info) {
            char buf[64]{};
            const unsigned long code = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionCode : 0;
            std::snprintf(buf, sizeof(buf), "SEH 0x%08lX", code);
            WriteCrashReport(buf);
            return EXCEPTION_CONTINUE_SEARCH;
        }
#endif
    }

    void CrashGuard::BeginBoot(std::string_view roleLabel) {
        s_RoleLabel = std::string(roleLabel);
        s_ActiveAddon.clear();
        s_PreviousCrashedAddon.clear();

        const auto lockPath = GetBootLockPath();
        if (std::ifstream in(lockPath, std::ios::binary); in) {
            try {
                std::ostringstream ss;
                ss << in.rdbuf();
                const auto j = nlohmann::json::parse(ss.str());
                s_PreviousCrashedAddon = j.value("activeAddon", "");
            } catch (...) {}
        }

        WriteLockFile();

        if (!s_HandlersInstalled) {
            std::signal(SIGSEGV, SignalHandler);
            std::signal(SIGABRT, SignalHandler);
            std::signal(SIGILL, SignalHandler);
            std::signal(SIGFPE, SignalHandler);
#if defined(_WIN32)
            SetUnhandledExceptionFilter(WinUnhandledFilter);
#endif
            s_HandlersInstalled = true;
        }
    }

    void CrashGuard::SetActiveAddon(std::string_view addonId) {
        s_ActiveAddon = std::string(addonId);
        WriteLockFile();
    }

    void CrashGuard::MarkBootSucceeded() {
        s_ActiveAddon.clear();
        std::error_code ec;
        std::filesystem::remove(GetBootLockPath(), ec);
    }

    std::string CrashGuard::ConsumePreviousCrashedAddon() {
        std::string out = std::move(s_PreviousCrashedAddon);
        s_PreviousCrashedAddon.clear();
        return out;
    }

}
