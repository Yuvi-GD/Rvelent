#pragma once

#include <cstdint>
#include <functional>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Interfaces/Platform/InputCodes.h"
#include "Kernel/Export.h"
#include "Kernel/InterfaceId.h"

namespace Rvelent {

    /**
     * @brief Lightweight, dependency-free synchronous & queued event bus.
     */
    class EventBus {
    public:
        template <typename EventT>
        class SinkView {
        public:
            explicit SinkView(EventBus& bus) : m_Bus(bus) {}

            template <auto Candidate, typename Type>
            void connect(Type* instance) {
                if (!instance) {
                    return;
                }
                const uint64_t eventId = InterfaceId<EventT>::Value();
                const uint64_t listenerKey = MakeListenerKey<Candidate>(instance);
                m_Bus.ConnectRaw(eventId, listenerKey, [instance](const void* payload) {
                    const auto& ev = *static_cast<const EventT*>(payload);
                    (instance->*Candidate)(ev);
                });
            }

            template <auto Candidate, typename Type>
            void disconnect(Type* instance) {
                if (!instance) {
                    return;
                }
                const uint64_t eventId = InterfaceId<EventT>::Value();
                const uint64_t listenerKey = MakeListenerKey<Candidate>(instance);
                m_Bus.DisconnectRaw(eventId, listenerKey);
            }

        private:
            template <auto Candidate, typename Type>
            static uint64_t MakeListenerKey(Type* instance) {
                struct MethodTag {};
                return InterfaceId<MethodTag>::Value() ^ static_cast<uint64_t>(reinterpret_cast<uintptr_t>(instance));
            }

            EventBus& m_Bus;
        };

        template <typename EventT>
        SinkView<EventT> Sink() {
            return SinkView<EventT>(*this);
        }

        template <typename EventT>
        void Trigger(const EventT& event) {
            TriggerRaw(InterfaceId<EventT>::Value(), &event);
        }

        template <typename EventT, typename... Args>
        void Enqueue(Args&&... args) {
            EventT ev{std::forward<Args>(args)...};
            const uint64_t id = InterfaceId<EventT>::Value();
            EnqueueRaw(id, [this, id, e = std::move(ev)]() {
                TriggerRaw(id, &e);
            });
        }

        RV_KERNEL_API void Dispatch();

    private:
        using RawHandler = std::function<void(const void*)>;

        RV_KERNEL_API void ConnectRaw(uint64_t eventId, uint64_t listenerKey, RawHandler handler);
        RV_KERNEL_API void DisconnectRaw(uint64_t eventId, uint64_t listenerKey);
        RV_KERNEL_API void TriggerRaw(uint64_t eventId, const void* payload);
        RV_KERNEL_API void EnqueueRaw(uint64_t eventId, std::function<void()> queuedDispatch);

        struct HandlerEntry {
            uint64_t listenerKey = 0;
            RawHandler fn;
        };

        std::unordered_map<uint64_t, std::vector<HandlerEntry>> m_Channels;
        std::vector<std::function<void()>> m_Queue;
    };

    struct WindowResizeEvent {
        uint32_t width = 0;
        uint32_t height = 0;
    };

    struct KeyPressedEvent {
        KeyCode key = KeyCode::Unknown;
        bool repeat = false;
    };

    struct KeyReleasedEvent {
        KeyCode key = KeyCode::Unknown;
    };

    struct MouseButtonPressedEvent {
        MouseButton button = MouseButton::Left;
        float x = 0.0f;
        float y = 0.0f;
    };

    struct MouseButtonReleasedEvent {
        MouseButton button = MouseButton::Left;
        float x = 0.0f;
        float y = 0.0f;
    };

    struct MouseMovedEvent {
        float x = 0.0f;
        float y = 0.0f;
        float deltaX = 0.0f;
        float deltaY = 0.0f;
    };

    struct MouseScrolledEvent {
        float offsetX = 0.0f;
        float offsetY = 0.0f;
    };

    struct EntitySelectedEvent {
        uint64_t entityId = 0;
    };

    struct VfsMountsChangedEvent {};

}
