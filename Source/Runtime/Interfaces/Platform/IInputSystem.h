#pragma once

#include <glm/glm.hpp>
#include "Runtime/Core/InterfaceId.h"
#include "Runtime/Core/Types.h"
#include "Runtime/Core/Input/InputCodes.h"

namespace Rvelent {

    class EventBus;

    /**
     * @brief Abstract Platform-Agnostic Input System.
     */
    class IInputSystem {
    public:
        RV_INTERFACE_NAME(IInputSystem)
        virtual ~IInputSystem() = default;

        virtual void BeginFrame() = 0;
        virtual void ProcessNativeEvent(const void* nativeEvent, EventBus& eventBus) = 0;

        virtual bool IsKeyDown(KeyCode key) const = 0;
        virtual bool WasKeyPressed(KeyCode key) const = 0;
        virtual bool WasKeyReleased(KeyCode key) const = 0;

        virtual bool IsMouseButtonDown(MouseButton button) const = 0;
        virtual bool WasMouseButtonPressed(MouseButton button) const = 0;

        virtual glm::vec2 GetMousePosition() const = 0;
        virtual glm::vec2 GetMouseDelta() const = 0;
        virtual glm::vec2 GetScrollDelta() const = 0;
    };

}
