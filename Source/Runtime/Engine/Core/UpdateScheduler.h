#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Rvelent {

    enum class UpdateStage : uint8_t {
        FrameStart = 0,
        Input,
        FixedSimulation,
        Update,
        PreRender,
        Render,
        PostRender,
        UI,
        FrameEnd,
        Paused,
        Count
    };

    namespace UpdatePriority {
        inline constexpr uint8_t Highest = 0x00;
        inline constexpr uint8_t High    = 0x40;
        inline constexpr uint8_t Medium  = 0x80;
        inline constexpr uint8_t Low     = 0xC0;
    }

    struct ScheduleHandle {
        uint64_t id = 0;
        bool IsValid() const { return id != 0; }
    };

    /**
     * @brief Deterministic stage + priority frame scheduler.
     * Modules schedule tasks into stages without coupling to RvelentEngine::Run().
     */
    class UpdateScheduler {
    public:
        using TaskFn = std::function<void(float deltaTime)>;

        ScheduleHandle Schedule(UpdateStage stage, uint8_t priority, std::string name, TaskFn fn);
        void Unschedule(ScheduleHandle handle);
        void DispatchStage(UpdateStage stage, float deltaTime);
        void Clear();

    private:
        struct Entry {
            uint64_t id = 0;
            uint8_t priority = UpdatePriority::Medium;
            std::string name;
            TaskFn fn;
        };

        struct StageBucket {
            std::vector<Entry> entries;
            bool dirty = false;
        };

        std::array<StageBucket, static_cast<size_t>(UpdateStage::Count)> m_Stages;
        uint64_t m_NextId = 1;
    };

}
