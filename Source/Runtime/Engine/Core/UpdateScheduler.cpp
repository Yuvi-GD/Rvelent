#include "Runtime/Engine/Core/UpdateScheduler.h"

#include <algorithm>

namespace Rvelent {

    ScheduleHandle UpdateScheduler::Schedule(UpdateStage stage, uint8_t priority, std::string name, TaskFn fn) {
        if (!fn || stage >= UpdateStage::Count) {
            return {};
        }
        auto& bucket = m_Stages[static_cast<size_t>(stage)];
        const uint64_t id = m_NextId++;
        bucket.entries.push_back(Entry{
            .id = id,
            .priority = priority,
            .name = std::move(name),
            .fn = std::move(fn)
        });
        bucket.dirty = true;
        return ScheduleHandle{id};
    }

    void UpdateScheduler::Unschedule(ScheduleHandle handle) {
        if (!handle.IsValid()) {
            return;
        }
        for (auto& bucket : m_Stages) {
            auto it = std::remove_if(bucket.entries.begin(), bucket.entries.end(), [handle](const Entry& e) {
                return e.id == handle.id;
            });
            if (it != bucket.entries.end()) {
                bucket.entries.erase(it, bucket.entries.end());
                return;
            }
        }
    }

    void UpdateScheduler::DispatchStage(UpdateStage stage, float deltaTime) {
        if (stage >= UpdateStage::Count) {
            return;
        }
        auto& bucket = m_Stages[static_cast<size_t>(stage)];
        if (bucket.dirty) {
            std::stable_sort(bucket.entries.begin(), bucket.entries.end(), [](const Entry& a, const Entry& b) {
                return a.priority < b.priority;
            });
            bucket.dirty = false;
        }

        // Copy lightweight callbacks or iterate by index in case a task unschedules cleanly
        for (size_t i = 0; i < bucket.entries.size(); ++i) {
            if (bucket.entries[i].fn) {
                bucket.entries[i].fn(deltaTime);
            }
        }
    }

    void UpdateScheduler::Clear() {
        for (auto& bucket : m_Stages) {
            bucket.entries.clear();
            bucket.dirty = false;
        }
    }

}
