#pragma once

#include <cstdint>
#include <functional>
#include <string_view>

#include "Runtime/Core/InterfaceId.h"
#include "Runtime/Core/Types.h"

namespace Rvelent {

    struct JobHandle {
        uint64_t id = 0;
        bool IsValid() const { return id != 0; }
    };

    /**
     * @brief Abstract multi-threaded task & parallel-for scheduler interface.
     *
     * Keeps EnkiTS, Taskflow, or the built-in thread pool behind a single
     * runtime contract without coupling gameplay/asset systems to a library.
     */
    class IJobSystem {
    public:
        RV_INTERFACE_NAME(IJobSystem)
        virtual ~IJobSystem() = default;

        virtual Result<void> Initialize(uint32_t workerCount = 0) = 0;
        virtual void Shutdown() = 0;

        virtual JobHandle Dispatch(std::function<void()> task) = 0;
        virtual void ParallelFor(uint32_t itemCount, uint32_t batchSize,
                                 const std::function<void(uint32_t start, uint32_t end)>& rangeFn) = 0;

        virtual void Wait(JobHandle handle) = 0;
        virtual void WaitForIdle() = 0;

        virtual uint32_t GetWorkerCount() const = 0;
        virtual std::string_view GetBackendName() const = 0;
    };

}
