#include "Runtime/Platform/Window.h"
#include "Runtime/Core/Log.h"

namespace Rvelent {

    Scope<IWindow> IWindow::Create(const WindowProps& props) {
        return CreateScope<SDLWindow>(props);
    }

    SDLWindow::SDLWindow(const WindowProps& props)
        : m_Width(props.width), m_Height(props.height), m_VSync(props.vsync) {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD)) {
            RV_CORE_ERROR("SDL_Init failed: {}", SDL_GetError());
            return;
        }

        const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
        m_Window = SDL_CreateWindow(props.title.c_str(), static_cast<int>(m_Width), static_cast<int>(m_Height), flags);
        if (!m_Window) {
            RV_CORE_ERROR("SDL_CreateWindow failed: {}", SDL_GetError());
            return;
        }

        RV_CORE_INFO("Created SDL3 Window '{}' ({}x{})", props.title, m_Width, m_Height);
    }

    SDLWindow::~SDLWindow() {
        if (m_Window) {
            SDL_DestroyWindow(m_Window);
            m_Window = nullptr;
        }
        SDL_Quit();
    }

    void SDLWindow::PollEvents(const RawEventHook& hook) {
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (hook) {
                hook(&event);
            }

            if (event.type == SDL_EVENT_QUIT) {
                m_CloseRequested = true;
            } else if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                       event.window.windowID == SDL_GetWindowID(m_Window)) {
                m_CloseRequested = true;
            } else if (event.type == SDL_EVENT_WINDOW_RESIZED &&
                       event.window.windowID == SDL_GetWindowID(m_Window)) {
                m_Width = static_cast<uint32_t>(event.window.data1);
                m_Height = static_cast<uint32_t>(event.window.data2);
                m_Resized = true;
            }
        }
    }

    void* SDLWindow::GetNativeHandle() const {
        if (!m_Window) {
            return nullptr;
        }

        const SDL_PropertiesID props = SDL_GetWindowProperties(m_Window);
#if defined(_WIN32)
        return SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
#elif defined(__APPLE__)
        return SDL_GetPointerProperty(props, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
#elif defined(__linux__)
        if (void* waylandSurface = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr)) {
            return waylandSurface;
        }
        return reinterpret_cast<void*>(
            static_cast<uintptr_t>(SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0)));
#else
        return nullptr;
#endif
    }

}
