#include "Core/Platform/PlatformInput.h"

#include <SDL3/SDL.h>

#include "Core/Services/EventBus.h"

namespace Rvelent {

    namespace {
        KeyCode TranslateScancode(SDL_Scancode scancode) {
            switch (scancode) {
                case SDL_SCANCODE_A: return KeyCode::A;
                case SDL_SCANCODE_B: return KeyCode::B;
                case SDL_SCANCODE_C: return KeyCode::C;
                case SDL_SCANCODE_D: return KeyCode::D;
                case SDL_SCANCODE_E: return KeyCode::E;
                case SDL_SCANCODE_F: return KeyCode::F;
                case SDL_SCANCODE_G: return KeyCode::G;
                case SDL_SCANCODE_H: return KeyCode::H;
                case SDL_SCANCODE_I: return KeyCode::I;
                case SDL_SCANCODE_J: return KeyCode::J;
                case SDL_SCANCODE_K: return KeyCode::K;
                case SDL_SCANCODE_L: return KeyCode::L;
                case SDL_SCANCODE_M: return KeyCode::M;
                case SDL_SCANCODE_N: return KeyCode::N;
                case SDL_SCANCODE_O: return KeyCode::O;
                case SDL_SCANCODE_P: return KeyCode::P;
                case SDL_SCANCODE_Q: return KeyCode::Q;
                case SDL_SCANCODE_R: return KeyCode::R;
                case SDL_SCANCODE_S: return KeyCode::S;
                case SDL_SCANCODE_T: return KeyCode::T;
                case SDL_SCANCODE_U: return KeyCode::U;
                case SDL_SCANCODE_V: return KeyCode::V;
                case SDL_SCANCODE_W: return KeyCode::W;
                case SDL_SCANCODE_X: return KeyCode::X;
                case SDL_SCANCODE_Y: return KeyCode::Y;
                case SDL_SCANCODE_Z: return KeyCode::Z;
                case SDL_SCANCODE_0: return KeyCode::D0;
                case SDL_SCANCODE_1: return KeyCode::D1;
                case SDL_SCANCODE_2: return KeyCode::D2;
                case SDL_SCANCODE_3: return KeyCode::D3;
                case SDL_SCANCODE_4: return KeyCode::D4;
                case SDL_SCANCODE_5: return KeyCode::D5;
                case SDL_SCANCODE_6: return KeyCode::D6;
                case SDL_SCANCODE_7: return KeyCode::D7;
                case SDL_SCANCODE_8: return KeyCode::D8;
                case SDL_SCANCODE_9: return KeyCode::D9;
                case SDL_SCANCODE_SPACE: return KeyCode::Space;
                case SDL_SCANCODE_RETURN: return KeyCode::Enter;
                case SDL_SCANCODE_ESCAPE: return KeyCode::Escape;
                case SDL_SCANCODE_TAB: return KeyCode::Tab;
                case SDL_SCANCODE_BACKSPACE: return KeyCode::Backspace;
                case SDL_SCANCODE_LSHIFT: return KeyCode::LeftShift;
                case SDL_SCANCODE_RSHIFT: return KeyCode::RightShift;
                case SDL_SCANCODE_LCTRL: return KeyCode::LeftCtrl;
                case SDL_SCANCODE_RCTRL: return KeyCode::RightCtrl;
                case SDL_SCANCODE_LALT: return KeyCode::LeftAlt;
                case SDL_SCANCODE_RALT: return KeyCode::RightAlt;
                case SDL_SCANCODE_UP: return KeyCode::Up;
                case SDL_SCANCODE_DOWN: return KeyCode::Down;
                case SDL_SCANCODE_LEFT: return KeyCode::Left;
                case SDL_SCANCODE_RIGHT: return KeyCode::Right;
                case SDL_SCANCODE_F1: return KeyCode::F1;
                case SDL_SCANCODE_F2: return KeyCode::F2;
                case SDL_SCANCODE_F3: return KeyCode::F3;
                case SDL_SCANCODE_F4: return KeyCode::F4;
                case SDL_SCANCODE_F5: return KeyCode::F5;
                case SDL_SCANCODE_F6: return KeyCode::F6;
                case SDL_SCANCODE_F7: return KeyCode::F7;
                case SDL_SCANCODE_F8: return KeyCode::F8;
                case SDL_SCANCODE_F9: return KeyCode::F9;
                case SDL_SCANCODE_F10: return KeyCode::F10;
                case SDL_SCANCODE_F11: return KeyCode::F11;
                case SDL_SCANCODE_F12: return KeyCode::F12;
                default: return KeyCode::Unknown;
            }
        }

        MouseButton TranslateMouseButton(uint8_t button) {
            switch (button) {
                case SDL_BUTTON_LEFT:   return MouseButton::Left;
                case SDL_BUTTON_MIDDLE: return MouseButton::Middle;
                case SDL_BUTTON_RIGHT:  return MouseButton::Right;
                case SDL_BUTTON_X1:     return MouseButton::X1;
                case SDL_BUTTON_X2:     return MouseButton::X2;
                default:                return MouseButton::Count;
            }
        }
    }

    void PlatformInput::BeginFrame() {
        m_PrevKeysDown = m_KeysDown;
        m_PrevMouseDown = m_MouseDown;
        m_MouseDelta = {0.0f, 0.0f};
        m_ScrollDelta = {0.0f, 0.0f};
    }

    void PlatformInput::ProcessNativeEvent(const void* nativeEvent, EventBus& eventBus) {
        if (!nativeEvent) {
            return;
        }
        const auto& e = *static_cast<const SDL_Event*>(nativeEvent);
        switch (e.type) {
            case SDL_EVENT_KEY_DOWN: {
                const KeyCode key = TranslateScancode(e.key.scancode);
                if (key != KeyCode::Unknown) {
                    m_KeysDown[static_cast<size_t>(key)] = true;
                    eventBus.Enqueue<KeyPressedEvent>(key, e.key.repeat);
                }
                break;
            }
            case SDL_EVENT_KEY_UP: {
                const KeyCode key = TranslateScancode(e.key.scancode);
                if (key != KeyCode::Unknown) {
                    m_KeysDown[static_cast<size_t>(key)] = false;
                    eventBus.Enqueue<KeyReleasedEvent>(key);
                }
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_DOWN: {
                const MouseButton btn = TranslateMouseButton(e.button.button);
                if (btn != MouseButton::Count) {
                    m_MouseDown[static_cast<size_t>(btn)] = true;
                    eventBus.Enqueue<MouseButtonPressedEvent>(btn, e.button.x, e.button.y);
                }
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_UP: {
                const MouseButton btn = TranslateMouseButton(e.button.button);
                if (btn != MouseButton::Count) {
                    m_MouseDown[static_cast<size_t>(btn)] = false;
                    eventBus.Enqueue<MouseButtonReleasedEvent>(btn, e.button.x, e.button.y);
                }
                break;
            }
            case SDL_EVENT_MOUSE_MOTION: {
                m_MousePos = {e.motion.x, e.motion.y};
                m_MouseDelta.x += e.motion.xrel;
                m_MouseDelta.y += e.motion.yrel;
                eventBus.Enqueue<MouseMovedEvent>(e.motion.x, e.motion.y, e.motion.xrel, e.motion.yrel);
                break;
            }
            case SDL_EVENT_MOUSE_WHEEL: {
                m_ScrollDelta.x += e.wheel.x;
                m_ScrollDelta.y += e.wheel.y;
                eventBus.Enqueue<MouseScrolledEvent>(e.wheel.x, e.wheel.y);
                break;
            }
            case SDL_EVENT_WINDOW_RESIZED: {
                eventBus.Enqueue<WindowResizeEvent>(
                    static_cast<uint32_t>(e.window.data1),
                    static_cast<uint32_t>(e.window.data2));
                break;
            }
            default:
                break;
        }
    }

    bool PlatformInput::IsKeyDown(KeyCode key) const {
        const auto idx = static_cast<size_t>(key);
        return idx < m_KeysDown.size() && m_KeysDown[idx];
    }

    bool PlatformInput::WasKeyPressed(KeyCode key) const {
        const auto idx = static_cast<size_t>(key);
        return idx < m_KeysDown.size() && m_KeysDown[idx] && !m_PrevKeysDown[idx];
    }

    bool PlatformInput::WasKeyReleased(KeyCode key) const {
        const auto idx = static_cast<size_t>(key);
        return idx < m_KeysDown.size() && !m_KeysDown[idx] && m_PrevKeysDown[idx];
    }

    bool PlatformInput::IsMouseButtonDown(MouseButton button) const {
        const auto idx = static_cast<size_t>(button);
        return idx < m_MouseDown.size() && m_MouseDown[idx];
    }

    bool PlatformInput::WasMouseButtonPressed(MouseButton button) const {
        const auto idx = static_cast<size_t>(button);
        return idx < m_MouseDown.size() && m_MouseDown[idx] && !m_PrevMouseDown[idx];
    }

}
