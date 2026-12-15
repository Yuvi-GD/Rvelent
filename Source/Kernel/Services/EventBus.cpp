#include "Kernel/Services/EventBus.h"

#include <algorithm>

namespace Rvelent {

    void EventBus::ConnectRaw(uint64_t eventId, uint64_t listenerKey, RawHandler handler) {
        auto& list = m_Channels[eventId];
        for (auto& existing : list) {
            if (existing.listenerKey == listenerKey) {
                existing.fn = std::move(handler);
                return;
            }
        }
        list.push_back(HandlerEntry{listenerKey, std::move(handler)});
    }

    void EventBus::DisconnectRaw(uint64_t eventId, uint64_t listenerKey) {
        const auto chIt = m_Channels.find(eventId);
        if (chIt == m_Channels.end()) {
            return;
        }
        auto& list = chIt->second;
        std::erase_if(list, [listenerKey](const HandlerEntry& e) {
            return e.listenerKey == listenerKey;
        });
    }

    void EventBus::TriggerRaw(uint64_t eventId, const void* payload) {
        const auto chIt = m_Channels.find(eventId);
        if (chIt == m_Channels.end() || !payload) {
            return;
        }
        // Iterate snapshot indices in case callbacks register/disconnect during dispatch
        const auto handlers = chIt->second;
        for (const auto& entry : handlers) {
            if (entry.fn) {
                entry.fn(payload);
            }
        }
    }

    void EventBus::EnqueueRaw(uint64_t /*eventId*/, std::function<void()> queuedDispatch) {
        if (queuedDispatch) {
            m_Queue.push_back(std::move(queuedDispatch));
        }
    }

    void EventBus::Dispatch() {
        if (m_Queue.empty()) {
            return;
        }
        auto pending = std::move(m_Queue);
        m_Queue.clear();
        for (auto& fn : pending) {
            if (fn) {
                fn();
            }
        }
    }

}
