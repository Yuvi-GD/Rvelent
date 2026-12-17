#include "Addons/Modules/Platform/Platform_SDL/Source/Window.h"
#include "Kernel/Diagnostics/Log.h"

namespace Rvelent {

    namespace {
        struct DialogRequest {
            SDLWindow* window = nullptr;
            IWindow::FileDialogCallback callback;
            std::vector<FileDialogFilter> filterStorage;
            std::vector<SDL_DialogFileFilter> sdlFilters;
            std::string defaultLocStorage;
        };

        std::string FormatDefaultDialogLocation(const std::filesystem::path& defaultLocation) {
            if (defaultLocation.empty()) {
                return {};
            }
            std::error_code ec;
            std::string out = defaultLocation.string();
            if (std::filesystem::is_directory(defaultLocation, ec) &&
                !out.empty() &&
                out.back() != '\\' &&
                out.back() != '/') {
                out.push_back(static_cast<char>(std::filesystem::path::preferred_separator));
            }
            return out;
        }
    }

    void SDLCALL SDLWindow::OnFileDialogFinished(void* userdata, const char* const* filelist, int /*filter*/) {
        auto* req = static_cast<DialogRequest*>(userdata);
        if (!req) {
            return;
        }

        std::vector<std::filesystem::path> selected;
        if (!filelist) {
            RV_CORE_ERROR("OS File dialog failed: {}", SDL_GetError());
        } else {
            for (int i = 0; filelist[i] != nullptr; ++i) {
                if (filelist[i][0] != '\0') {
                    selected.emplace_back(filelist[i]);
                }
            }
        }

        if (req->window && req->callback) {
            auto cb = std::move(req->callback);
            req->window->EnqueueMainCallback([cb = std::move(cb), selected = std::move(selected)]() {
                cb(selected);
            });
        }
        delete req;
    }

    void SDLWindow::EnqueueMainCallback(std::function<void()> fn) {
        std::lock_guard lock(m_DialogMutex);
        m_PendingMainCallbacks.push_back(std::move(fn));
    }

    void SDLWindow::OpenFileDialog(
        const std::vector<FileDialogFilter>& filters,
        const std::filesystem::path& defaultLocation,
        bool allowMultiple,
        FileDialogCallback callback) {
        if (!m_Window || !callback) {
            return;
        }

        // SDL_ShowOpenFileDialog requires filter strings/structs to stay valid until callback fires.
        auto* req = new DialogRequest{};
        req->window = this;
        req->callback = std::move(callback);
        req->filterStorage = filters;
        req->sdlFilters.reserve(req->filterStorage.size());
        for (const auto& f : req->filterStorage) {
            req->sdlFilters.push_back(SDL_DialogFileFilter{f.name.c_str(), f.pattern.c_str()});
        }

        req->defaultLocStorage = FormatDefaultDialogLocation(defaultLocation);

        SDL_ShowOpenFileDialog(
            OnFileDialogFinished,
            req,
            m_Window,
            req->sdlFilters.empty() ? nullptr : req->sdlFilters.data(),
            static_cast<int>(req->sdlFilters.size()),
            req->defaultLocStorage.empty() ? nullptr : req->defaultLocStorage.c_str(),
            allowMultiple);
    }

    void SDLWindow::OpenFolderDialog(
        const std::filesystem::path& defaultLocation,
        FileDialogCallback callback) {
        if (!m_Window || !callback) {
            return;
        }

        auto* req = new DialogRequest{};
        req->window = this;
        req->callback = std::move(callback);
        req->defaultLocStorage = FormatDefaultDialogLocation(defaultLocation);

        SDL_ShowOpenFolderDialog(
            OnFileDialogFinished,
            req,
            m_Window,
            req->defaultLocStorage.empty() ? nullptr : req->defaultLocStorage.c_str(),
            false);
    }

    bool SDLCALL SDLWindow::OnEventWatch(void* userdata, SDL_Event* event) {
        auto* self = static_cast<SDLWindow*>(userdata);
        if (!self || !event || self->m_InPollEvents || !self->m_Window) {
            return true;
        }

        if (event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED &&
            event->window.windowID == self->m_WindowId) {
            const uint32_t w = static_cast<uint32_t>(event->window.data1);
            const uint32_t h = static_cast<uint32_t>(event->window.data2);
            if (w > 0 && h > 0) {
                self->m_Width = w;
                self->m_Height = h;
                if (self->m_LiveResizeCallback) {
                    self->m_LiveResizeCallback(w, h);
                }
            }
        } else if (event->type == SDL_EVENT_WINDOW_EXPOSED &&
                   event->window.windowID == self->m_WindowId) {
            if (self->m_LiveResizeCallback && self->m_Width > 0 && self->m_Height > 0) {
                self->m_LiveResizeCallback(self->m_Width, self->m_Height);
            }
        }
        return true;
    }

    SDLWindow::SDLWindow(const WindowProps& props)
        : m_Width(props.width), m_Height(props.height), m_VSync(props.vsync) {
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD)) {
            RV_CORE_ERROR("SDL_InitSubSystem failed: {}", SDL_GetError());
            return;
        }

        const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
        m_Window = SDL_CreateWindow(props.title.c_str(), static_cast<int>(m_Width), static_cast<int>(m_Height), flags);
        if (!m_Window) {
            RV_CORE_ERROR("SDL_CreateWindow failed: {}", SDL_GetError());
            return;
        }

        m_WindowId = SDL_GetWindowID(m_Window);
        SDL_AddEventWatch(OnEventWatch, this);
        RV_CORE_INFO("Created SDL3 Window '{}' ({}x{})", props.title, m_Width, m_Height);
    }

    SDLWindow::~SDLWindow() {
        if (m_Window) {
            SDL_RemoveEventWatch(OnEventWatch, this);
            SDL_DestroyWindow(m_Window);
            m_Window = nullptr;
        }
        SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD);
        if (SDL_WasInit(0) == 0) {
            SDL_Quit();
        }
    }

    void SDLWindow::PollEvents(const RawEventHook& hook) {
        {
            std::vector<std::function<void()>> toRun;
            {
                std::lock_guard lock(m_DialogMutex);
                toRun.swap(m_PendingMainCallbacks);
            }
            for (auto& fn : toRun) {
                if (fn) {
                    fn();
                }
            }
        }

        m_InPollEvents = true;
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (hook) {
                hook(&event);
            }

            if (event.type == SDL_EVENT_QUIT) {
                m_CloseRequested = true;
            } else if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                       event.window.windowID == m_WindowId) {
                m_CloseRequested = true;
            } else if (event.type == SDL_EVENT_WINDOW_RESIZED &&
                       event.window.windowID == m_WindowId) {
                m_Width = static_cast<uint32_t>(event.window.data1);
                m_Height = static_cast<uint32_t>(event.window.data2);
                m_Resized = true;
            }
        }
        m_InPollEvents = false;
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
