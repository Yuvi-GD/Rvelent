#include "Core/Platform/PlatformWindow.h"

#include <SDL3/SDL.h>

#include "Core/Diagnostics/Log.h"

namespace Rvelent {

    struct PlatformWindowImpl {
        static bool SDLCALL OnEventWatch(void* userdata, SDL_Event* event) {
            auto* self = static_cast<PlatformWindow*>(userdata);
            if (!self || !event || self->m_InLiveResize || !self->m_Window) {
                return true;
            }
            struct LiveResizeGuard {
                bool& flag;
                explicit LiveResizeGuard(bool& f) : flag(f) { flag = true; }
                ~LiveResizeGuard() { flag = false; }
            };
            if (event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED &&
                event->window.windowID == self->m_WindowId) {
                const uint32_t w = static_cast<uint32_t>(event->window.data1);
                const uint32_t h = static_cast<uint32_t>(event->window.data2);
                if (w > 0 && h > 0) {
                    self->m_Width = w;
                    self->m_Height = h;
                    if (self->m_LiveResizeCallback) {
                        LiveResizeGuard guard(self->m_InLiveResize);
                        self->m_LiveResizeCallback(w, h);
                    }
                }
            } else if (event->type == SDL_EVENT_WINDOW_EXPOSED &&
                       event->window.windowID == self->m_WindowId) {
                if (self->m_LiveResizeCallback && self->m_Width > 0 && self->m_Height > 0) {
                    LiveResizeGuard guard(self->m_InLiveResize);
                    self->m_LiveResizeCallback(self->m_Width, self->m_Height);
                }
            }
            return true;
        }

        static SDL_HitTestResult SDLCALL OnHitTest(SDL_Window* win, const SDL_Point* area, void* data) {
            auto* self = static_cast<PlatformWindow*>(data);
            if (!self || !win || !area || !self->m_Borderless) {
                return SDL_HITTEST_NORMAL;
            }
            int w = 0, h = 0;
            SDL_GetWindowSize(win, &w, &h);
            constexpr int kBorder = 6;
            const bool left = area->x < kBorder;
            const bool right = area->x >= w - kBorder;
            const bool top = area->y < kBorder;
            const bool bottom = area->y >= h - kBorder;

            if (!self->IsMaximized()) {
                if (top && left) return SDL_HITTEST_RESIZE_TOPLEFT;
                if (top && right) return SDL_HITTEST_RESIZE_TOPRIGHT;
                if (bottom && left) return SDL_HITTEST_RESIZE_BOTTOMLEFT;
                if (bottom && right) return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
                if (top) return SDL_HITTEST_RESIZE_TOP;
                if (bottom) return SDL_HITTEST_RESIZE_BOTTOM;
                if (left) return SDL_HITTEST_RESIZE_LEFT;
                if (right) return SDL_HITTEST_RESIZE_RIGHT;
            }

            if (self->m_HitTestHeight > 0.0f &&
                area->y >= 0 && area->y < static_cast<int>(self->m_HitTestHeight) &&
                area->x >= static_cast<int>(self->m_HitTestLeftExclude) &&
                area->x < w - static_cast<int>(self->m_HitTestRightExclude)) {
                return SDL_HITTEST_DRAGGABLE;
            }
            return SDL_HITTEST_NORMAL;
        }

        struct DialogRequest {
            PlatformWindow* window = nullptr;
            PlatformWindow::FileDialogCallback callback;
            std::vector<FileDialogFilter> filterStorage;
            std::vector<SDL_DialogFileFilter> sdlFilters;
            std::string defaultLocStorage;
        };

        static void SDLCALL OnFileDialogFinished(void* userdata, const char* const* filelist, int /*filter*/) {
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
    };

    namespace {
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

    PlatformWindow::PlatformWindow(const WindowProps& props)
        : m_Width(props.width), m_Height(props.height), m_VSync(props.vsync), m_Borderless(props.borderless) {
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD)) {
            RV_CORE_ERROR("SDL_InitSubSystem failed: {}", SDL_GetError());
            return;
        }

        SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
        if (m_Borderless) {
            flags |= SDL_WINDOW_BORDERLESS;
        }
        SDL_Window* win = SDL_CreateWindow(props.title.c_str(), static_cast<int>(m_Width), static_cast<int>(m_Height), flags);
        if (!win) {
            RV_CORE_ERROR("SDL_CreateWindow failed: {}", SDL_GetError());
            return;
        }

        m_Window = win;
        m_WindowId = SDL_GetWindowID(win);
        if (m_Borderless) {
            SDL_SetWindowHitTest(win, PlatformWindowImpl::OnHitTest, this);
        }
        SDL_AddEventWatch(PlatformWindowImpl::OnEventWatch, this);
        RV_CORE_INFO("Created SDL3 Window '{}' ({}x{})", props.title, m_Width, m_Height);
    }

    PlatformWindow::~PlatformWindow() {
        if (m_Window) {
            SDL_RemoveEventWatch(PlatformWindowImpl::OnEventWatch, this);
            SDL_DestroyWindow(static_cast<SDL_Window*>(m_Window));
            m_Window = nullptr;
        }
        SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD);
        if (SDL_WasInit(0) == 0) {
            SDL_Quit();
        }
    }

    void PlatformWindow::EnqueueMainCallback(std::function<void()> fn) {
        std::lock_guard lock(m_DialogMutex);
        m_PendingMainCallbacks.push_back(std::move(fn));
    }

    void PlatformWindow::OpenFileDialog(
        const std::vector<FileDialogFilter>& filters,
        const std::filesystem::path& defaultLocation,
        bool allowMultiple,
        FileDialogCallback callback) {
        if (!m_Window || !callback) {
            return;
        }
        auto* req = new PlatformWindowImpl::DialogRequest{};
        req->window = this;
        req->callback = std::move(callback);
        req->filterStorage = filters;
        req->sdlFilters.reserve(req->filterStorage.size());
        for (const auto& f : req->filterStorage) {
            req->sdlFilters.push_back(SDL_DialogFileFilter{f.name.c_str(), f.pattern.c_str()});
        }
        req->defaultLocStorage = FormatDefaultDialogLocation(defaultLocation);

        SDL_ShowOpenFileDialog(
            PlatformWindowImpl::OnFileDialogFinished,
            req,
            static_cast<SDL_Window*>(m_Window),
            req->sdlFilters.empty() ? nullptr : req->sdlFilters.data(),
            static_cast<int>(req->sdlFilters.size()),
            req->defaultLocStorage.empty() ? nullptr : req->defaultLocStorage.c_str(),
            allowMultiple);
    }

    void PlatformWindow::OpenFolderDialog(
        const std::filesystem::path& defaultLocation,
        FileDialogCallback callback) {
        if (!m_Window || !callback) {
            return;
        }
        auto* req = new PlatformWindowImpl::DialogRequest{};
        req->window = this;
        req->callback = std::move(callback);
        req->defaultLocStorage = FormatDefaultDialogLocation(defaultLocation);

        SDL_ShowOpenFolderDialog(
            PlatformWindowImpl::OnFileDialogFinished,
            req,
            static_cast<SDL_Window*>(m_Window),
            req->defaultLocStorage.empty() ? nullptr : req->defaultLocStorage.c_str(),
            false);
    }

    void PlatformWindow::PollEvents(const RawEventHook& hook) {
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
                const uint32_t w = static_cast<uint32_t>(event.window.data1);
                const uint32_t h = static_cast<uint32_t>(event.window.data2);
                if (w != m_Width || h != m_Height) {
                    m_Width = w;
                    m_Height = h;
                    m_Resized = true;
                }
            }
        }
    }

    float PlatformWindow::GetDisplayScale() const {
        return m_Window ? SDL_GetWindowDisplayScale(static_cast<SDL_Window*>(m_Window)) : 1.0f;
    }

    void PlatformWindow::Minimize() {
        if (m_Window) {
            SDL_MinimizeWindow(static_cast<SDL_Window*>(m_Window));
        }
    }

    void PlatformWindow::ToggleMaximize() {
        if (!m_Window) {
            return;
        }
        auto* win = static_cast<SDL_Window*>(m_Window);
        if (IsMaximized()) {
            SDL_RestoreWindow(win);
        } else {
            SDL_MaximizeWindow(win);
        }
    }

    bool PlatformWindow::IsMaximized() const {
        return m_Window && ((SDL_GetWindowFlags(static_cast<SDL_Window*>(m_Window)) & SDL_WINDOW_MAXIMIZED) != 0);
    }

    void* PlatformWindow::GetNativeHandle() const {
        if (!m_Window) {
            return nullptr;
        }
        const SDL_PropertiesID props = SDL_GetWindowProperties(static_cast<SDL_Window*>(m_Window));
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
