#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#include "Runtime/Interfaces/Threading/IJobSystem.h"

namespace Rvelent {

    class ThreadPoolJobSystem final : public IJobSystem {
    public:
        ThreadPoolJobSystem() = default;
        ~ThreadPoolJobSystem() override;

        Result<void> Initialize(uint32_t workerCount = 0) override;
        void Shutdown() override;

        JobHandle Dispatch(std::function<void()> task) override;
        void ParallelFor(uint32_t itemCount, uint32_t batchSize,
                         const std::function<void(uint32_t start, uint32_t end)>& rangeFn) override;

        void Wait(JobHandle handle) override;
        void WaitForIdle() override;

        uint32_t GetWorkerCount() const override { return static_cast<uint32_t>(m_Workers.size()); }
        std::string_view GetBackendName() const override { return "ThreadPool"; }

    private:
        struct QueuedTask {
            uint64_t id = 0;
            std::function<void()> fn;
            std::shared_ptr<std::atomic<bool>> done;
        };

        void WorkerLoop();

        std::vector<std::thread> m_Workers;
        std::deque<QueuedTask> m_Queue;
        std::unordered_map<uint64_t, std::shared_ptr<std::atomic<bool>>> m_InFlight;

        std::mutex m_Mutex;
        std::condition_variable m_WakeCV;
        std::condition_variable m_DoneCV;

        uint64_t m_NextJobId = 1;
        uint32_t m_ActiveTasks = 0;
        bool m_Stopping = false;
        bool m_Initialized = false;
    };

}
