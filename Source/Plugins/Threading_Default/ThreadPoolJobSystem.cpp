#include "Plugins/Threading_Default/ThreadPoolJobSystem.h"
#include "Runtime/Core/Diagnostics/Log.h"

#include <algorithm>

namespace Rvelent {

    Scope<IJobSystem> IJobSystem::CreateDefault() {
        return CreateScope<ThreadPoolJobSystem>();
    }

    ThreadPoolJobSystem::~ThreadPoolJobSystem() {
        Shutdown();
    }

    Result<void> ThreadPoolJobSystem::Initialize(uint32_t workerCount) {
        if (m_Initialized) {
            return {};
        }

        if (workerCount == 0) {
            const uint32_t hw = std::thread::hardware_concurrency();
            workerCount = hw > 2 ? (hw - 1) : 1;
        }
        workerCount = std::clamp(workerCount, 1u, 32u);

        m_Stopping = false;
        m_Workers.reserve(workerCount);
        for (uint32_t i = 0; i < workerCount; ++i) {
            m_Workers.emplace_back([this]() { WorkerLoop(); });
        }

        m_Initialized = true;
        RV_CORE_INFO("ThreadPoolJobSystem initialized with {} worker(s)", workerCount);
        return {};
    }

    void ThreadPoolJobSystem::Shutdown() {
        if (!m_Initialized) {
            return;
        }

        {
            std::lock_guard lock(m_Mutex);
            m_Stopping = true;
        }
        m_WakeCV.notify_all();

        for (auto& w : m_Workers) {
            if (w.joinable()) {
                w.join();
            }
        }
        m_Workers.clear();
        m_Queue.clear();
        m_InFlight.clear();
        m_ActiveTasks = 0;
        m_Initialized = false;
    }

    void ThreadPoolJobSystem::WorkerLoop() {
        for (;;) {
            QueuedTask item;
            {
                std::unique_lock lock(m_Mutex);
                m_WakeCV.wait(lock, [this]() { return m_Stopping || !m_Queue.empty(); });
                if (m_Stopping && m_Queue.empty()) {
                    return;
                }
                item = std::move(m_Queue.front());
                m_Queue.pop_front();
                ++m_ActiveTasks;
            }

            if (item.fn) {
                item.fn();
            }

            {
                std::lock_guard lock(m_Mutex);
                if (item.done) {
                    item.done->store(true, std::memory_order_release);
                }
                m_InFlight.erase(item.id);
                --m_ActiveTasks;
            }
            m_DoneCV.notify_all();
        }
    }

    JobHandle ThreadPoolJobSystem::Dispatch(std::function<void()> task) {
        if (!m_Initialized || !task) {
            if (task) task();
            return {};
        }

        auto doneFlag = std::make_shared<std::atomic<bool>>(false);
        uint64_t id = 0;
        {
            std::lock_guard lock(m_Mutex);
            id = m_NextJobId++;
            m_InFlight[id] = doneFlag;
            m_Queue.push_back(QueuedTask{id, std::move(task), doneFlag});
        }
        m_WakeCV.notify_one();
        return JobHandle{id};
    }

    void ThreadPoolJobSystem::ParallelFor(uint32_t itemCount, uint32_t batchSize,
                                          const std::function<void(uint32_t start, uint32_t end)>& rangeFn) {
        if (itemCount == 0 || !rangeFn) {
            return;
        }
        const uint32_t safeBatch = std::max(1u, batchSize);
        if (!m_Initialized || itemCount <= safeBatch || m_Workers.empty()) {
            rangeFn(0, itemCount);
            return;
        }

        std::vector<JobHandle> handles;
        uint32_t cursor = 0;
        // Leave last batch for caller thread so calling thread helps cleanly
        while (cursor + safeBatch < itemCount) {
            const uint32_t start = cursor;
            const uint32_t end = start + safeBatch;
            handles.push_back(Dispatch([start, end, &rangeFn]() {
                rangeFn(start, end);
            }));
            cursor = end;
        }
        rangeFn(cursor, itemCount);

        for (const auto& h : handles) {
            Wait(h);
        }
    }

    void ThreadPoolJobSystem::Wait(JobHandle handle) {
        if (!handle.IsValid()) {
            return;
        }
        std::shared_ptr<std::atomic<bool>> flag;
        {
            std::lock_guard lock(m_Mutex);
            const auto it = m_InFlight.find(handle.id);
            if (it == m_InFlight.end()) {
                return;
            }
            flag = it->second;
        }
        std::unique_lock lock(m_Mutex);
        m_DoneCV.wait(lock, [&flag]() { return flag->load(std::memory_order_acquire); });
    }

    void ThreadPoolJobSystem::WaitForIdle() {
        std::unique_lock lock(m_Mutex);
        m_DoneCV.wait(lock, [this]() { return m_Queue.empty() && m_ActiveTasks == 0; });
    }

}
