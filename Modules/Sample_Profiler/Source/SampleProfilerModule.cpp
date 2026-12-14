#include <chrono>
#include <cstdint>
#include <string_view>
#include <vector>

#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Engine/Core/ServiceRegistry.h"
#include "Runtime/Engine/Core/UpdateScheduler.h"
#include "Runtime/Interfaces/Core/IModule.h"
#include "Runtime/Interfaces/Profiling/IProfiler.h"

namespace Rvelent {

    class BasicChronoProfiler final : public IProfiler {
    public:
        void BeginFrame() override {
            ++m_FrameCount;
            m_FrameStart = std::chrono::steady_clock::now();
        }

        void EndFrame() override {
            m_LastFrameMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - m_FrameStart).count();
        }

        void BeginScope(const char* name) override {
            m_ScopeStack.push_back(ScopeEntry{name ? name : "", std::chrono::steady_clock::now()});
        }

        void EndScope() override {
            if (!m_ScopeStack.empty()) {
                m_ScopeStack.pop_back();
            }
        }

        std::string_view GetBackendName() const override {
            return "SampleChronoProfiler";
        }

        uint64_t GetFrameCount() const { return m_FrameCount; }
        double GetLastFrameMs() const { return m_LastFrameMs; }

    private:
        struct ScopeEntry {
            const char* name = "";
            std::chrono::steady_clock::time_point start{};
        };

        uint64_t m_FrameCount = 0;
        double m_LastFrameMs = 0.0;
        std::chrono::steady_clock::time_point m_FrameStart{};
        std::vector<ScopeEntry> m_ScopeStack;
    };

    class SampleProfilerModule final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "Sample_Profiler",
                .displayName = "Sample Telemetry Profiler",
                .version = "0.1.0",
                .scope = ModuleScope::EngineRuntime,
                .provides = {"IProfiler"},
                .requiresModules = {},
                .requiresInterfaces = {"IJobSystem"}
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            host.GetServices().RegisterExternal<IProfiler>(&m_Profiler);
            m_BeginHandle = host.GetScheduler().Schedule(
                UpdateStage::FrameStart, UpdatePriority::Highest, "SampleProfilerBegin",
                [this](float) { m_Profiler.BeginFrame(); });
            m_EndHandle = host.GetScheduler().Schedule(
                UpdateStage::FrameEnd, UpdatePriority::Low, "SampleProfilerEnd",
                [this](float) { m_Profiler.EndFrame(); });

            RV_INFO("[Sample_Profiler] External IProfiler module started ('{}')", m_Profiler.GetBackendName());
            return {};
        }

        void Shutdown(IModuleHost& host) override {
            host.GetScheduler().Unschedule(m_EndHandle);
            host.GetScheduler().Unschedule(m_BeginHandle);
            host.GetServices().Unregister<IProfiler>();
            RV_INFO("[Sample_Profiler] External IProfiler module shut down (frames profiled: {})", m_Profiler.GetFrameCount());
        }

    private:
        BasicChronoProfiler m_Profiler;
        ScheduleHandle m_BeginHandle;
        ScheduleHandle m_EndHandle;
    };

}

RV_EXPORT_DYNAMIC_MODULE(Rvelent::SampleProfilerModule, "Sample_Profiler")
