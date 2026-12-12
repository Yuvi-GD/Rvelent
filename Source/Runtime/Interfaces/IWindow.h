#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "Runtime/Core/Types.h"

namespace Rvelent {

    struct WindowProps {
        std::string title = "Rvelent Engine";
        uint32_t width = 1600;
        uint32_t height = 900;
        bool vsync = true;
    };

    /**
     * @brief Abstract platform window interface (backend-agnostic).
     */
    class IWindow {
    public:
        using RawEventHook = std::function<void(const void* nativeEvent)>;

        virtual ~IWindow() = default;

        virtual void PollEvents(const RawEventHook& hook = nullptr) = 0;

        virtual uint32_t GetWidth() const = 0;
        virtual uint32_t GetHeight() const = 0;

        virtual void* GetNativeWindow() const = 0; // Framework handle (e.g. SDL_Window*)
        virtual void* GetNativeHandle() const = 0; // OS handle (HWND, NSWindow*, X11 Window)

        virtual void SetVSync(bool enabled) = 0;
        virtual bool IsVSync() const = 0;
        virtual bool IsCloseRequested() const = 0;
        virtual bool WasResized() const = 0;
        virtual void ClearResizedFlag() = 0;

        static Scope<IWindow> Create(const WindowProps& props = {});
    };

}
