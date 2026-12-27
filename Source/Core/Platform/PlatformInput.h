#pragma once

#include <array>
#include <glm/glm.hpp>

#include "Core/Export.h"
#include "Core/Platform/InputCodes.h"

namespace Rvelent {

    class EventBus;

    /**
     * @brief Core input state wrapper. SDL3 headers stay strictly private inside PlatformInput.cpp.
     */
    class PlatformInput {
    public:
        PlatformInput() = default;
        ~PlatformInput() = default;

        RV_API void BeginFrame();
        RV_API void ProcessNativeEvent(const void* nativeEvent, EventBus& eventBus);

        RV_API bool IsKeyDown(KeyCode key) const;
        RV_API bool WasKeyPressed(KeyCode key) const;
        RV_API bool WasKeyReleased(KeyCode key) const;

        RV_API bool IsMouseButtonDown(MouseButton button) const;
        RV_API bool WasMouseButtonPressed(MouseButton button) const;

        glm::vec2 GetMousePosition() const { return m_MousePos; }
        glm::vec2 GetMouseDelta() const { return m_MouseDelta; }
        glm::vec2 GetScrollDelta() const { return m_ScrollDelta; }

    private:
        std::array<bool, static_cast<size_t>(KeyCode::Count)> m_KeysDown{};
        std::array<bool, static_cast<size_t>(KeyCode::Count)> m_PrevKeysDown{};

        std::array<bool, static_cast<size_t>(MouseButton::Count)> m_MouseDown{};
        std::array<bool, static_cast<size_t>(MouseButton::Count)> m_PrevMouseDown{};

        glm::vec2 m_MousePos{0.0f};
        glm::vec2 m_MouseDelta{0.0f};
        glm::vec2 m_ScrollDelta{0.0f};
    };

}
