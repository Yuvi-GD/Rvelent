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
     * @brief Abstract OS window interface (ApplicationCore).
     */
    class IWindow {
    public:
        using RawEventHook = std::function<void(const void* nativeEvent)>;
        using LiveResizeCallback = std::function<void(uint32_t width, uint32_t height)>;

        virtual ~IWindow() = default;

        virtual void PollEvents(const RawEventHook& hook = nullptr) = 0;
        virtual void SetLiveResizeCallback(LiveResizeCallback callback) = 0;

        virtual uint32_t GetWidth() const = 0;
        virtual uint32_t GetHeight() const = 0;

        virtual void* GetNativeWindow() const = 0;
        virtual void* GetNativeHandle() const = 0;

        virtual void SetVSync(bool enabled) = 0;
        virtual bool IsVSync() const = 0;
        virtual bool IsCloseRequested() const = 0;
        virtual bool WasResized() const = 0;
        virtual void ClearResizedFlag() = 0;

        static Scope<IWindow> Create(const WindowProps& props = {});
    };

}
