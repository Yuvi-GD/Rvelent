#pragma once

#include <cstdint>
#include <entt/entt.hpp>
#include "Runtime/Core/Input/InputCodes.h"

namespace Rvelent {

    template <typename... Args>
    class Signal {
    public:
        auto Sink() { return m_Sigh.sink(); }

        void Publish(Args... args) {
            m_Sigh.publish(std::forward<Args>(args)...);
        }

    private:
        entt::sigh<void(Args...)> m_Sigh;
    };

    class EventBus {
    public:
        template <typename EventT>
        auto Sink() {
            return m_Dispatcher.sink<EventT>();
        }

        template <typename EventT>
        void Trigger(const EventT& event) {
            m_Dispatcher.trigger(event);
        }

        template <typename EventT, typename... Args>
        void Enqueue(Args&&... args) {
            m_Dispatcher.enqueue<EventT>(std::forward<Args>(args)...);
        }

        void Dispatch() {
            m_Dispatcher.update();
        }

    private:
        entt::dispatcher m_Dispatcher;
    };

    // Standard Engine Events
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
        entt::entity entity = entt::null;
    };

}
