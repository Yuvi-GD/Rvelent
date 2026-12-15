#pragma once

#include <array>
#include <SDL3/SDL.h>
#include "Runtime/Interfaces/Platform/IInputSystem.h"

namespace Rvelent {

    class SDLInput final : public IInputSystem {
    public:
        SDLInput() = default;
        ~SDLInput() override = default;

        void BeginFrame() override;
        void ProcessNativeEvent(const void* nativeEvent, EventBus& eventBus) override;

        bool IsKeyDown(KeyCode key) const override;
        bool WasKeyPressed(KeyCode key) const override;
        bool WasKeyReleased(KeyCode key) const override;

        bool IsMouseButtonDown(MouseButton button) const override;
        bool WasMouseButtonPressed(MouseButton button) const override;

        glm::vec2 GetMousePosition() const override { return m_MousePos; }
        glm::vec2 GetMouseDelta() const override { return m_MouseDelta; }
        glm::vec2 GetScrollDelta() const override { return m_ScrollDelta; }

    private:
        static KeyCode TranslateScancode(SDL_Scancode scancode);
        static MouseButton TranslateMouseButton(uint8_t button);

        std::array<bool, static_cast<size_t>(KeyCode::Count)> m_KeysDown{};
        std::array<bool, static_cast<size_t>(KeyCode::Count)> m_PrevKeysDown{};

        std::array<bool, static_cast<size_t>(MouseButton::Count)> m_MouseDown{};
        std::array<bool, static_cast<size_t>(MouseButton::Count)> m_PrevMouseDown{};

        glm::vec2 m_MousePos{0.0f};
        glm::vec2 m_MouseDelta{0.0f};
        glm::vec2 m_ScrollDelta{0.0f};
    };

}
