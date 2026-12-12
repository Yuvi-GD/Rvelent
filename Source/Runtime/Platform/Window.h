#pragma once

#include <SDL3/SDL.h>
#include "Runtime/Interfaces/IWindow.h"

namespace Rvelent {

    class SDLWindow final : public IWindow {
    public:
        explicit SDLWindow(const WindowProps& props);
        ~SDLWindow() override;

        void PollEvents(const RawEventHook& hook = nullptr) override;

        uint32_t GetWidth() const override { return m_Width; }
        uint32_t GetHeight() const override { return m_Height; }

        void* GetNativeWindow() const override { return m_Window; }
        void* GetNativeHandle() const override;

        void SetVSync(bool enabled) override { m_VSync = enabled; }
        bool IsVSync() const override { return m_VSync; }
        bool IsCloseRequested() const override { return m_CloseRequested; }
        bool WasResized() const override { return m_Resized; }
        void ClearResizedFlag() override { m_Resized = false; }

    private:
        SDL_Window* m_Window = nullptr;
        uint32_t m_Width = 0;
        uint32_t m_Height = 0;
        bool m_VSync = true;
        bool m_CloseRequested = false;
        bool m_Resized = false;
    };

}
