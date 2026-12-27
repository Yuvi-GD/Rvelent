#pragma once

#include <mutex>
#include <vector>
#include <SDL3/SDL.h>
#include "Interfaces/Platform/IWindow.h"

namespace Rvelent {

    class SDLWindow final : public IWindow {
    public:
        explicit SDLWindow(const WindowProps& props);
        ~SDLWindow() override;

        void PollEvents(const RawEventHook& hook = nullptr) override;
        void SetLiveResizeCallback(LiveResizeCallback callback) override {
            m_LiveResizeCallback = std::move(callback);
        }

        void OpenFileDialog(
            const std::vector<FileDialogFilter>& filters,
            const std::filesystem::path& defaultLocation,
            bool allowMultiple,
            FileDialogCallback callback) override;

        void OpenFolderDialog(
            const std::filesystem::path& defaultLocation,
            FileDialogCallback callback) override;

        uint32_t GetWidth() const override { return m_Width; }
        uint32_t GetHeight() const override { return m_Height; }
        float GetDisplayScale() const override {
            return m_Window ? SDL_GetWindowDisplayScale(m_Window) : 1.0f;
        }

        void* GetNativeWindow() const override { return m_Window; }
        void* GetNativeHandle() const override;

        void SetVSync(bool enabled) override { m_VSync = enabled; }
        bool IsVSync() const override { return m_VSync; }
        void RequestClose() override { m_CloseRequested = true; }
        bool IsCloseRequested() const override { return m_CloseRequested; }
        void Minimize() override;
        void ToggleMaximize() override;
        bool IsMaximized() const override;
        void SetTitleBarHitTest(float heightPx, float leftExcludePx, float rightExcludePx) override {
            m_HitTestHeight = heightPx;
            m_HitTestLeftExclude = leftExcludePx;
            m_HitTestRightExclude = rightExcludePx;
        }
        bool WasResized() const override { return m_Resized; }
        void ClearResizedFlag() override { m_Resized = false; }

    private:
        static bool SDLCALL OnEventWatch(void* userdata, SDL_Event* event);
        static SDL_HitTestResult SDLCALL OnHitTest(SDL_Window* win, const SDL_Point* area, void* data);
        static void SDLCALL OnFileDialogFinished(void* userdata, const char* const* filelist, int filter);
        void EnqueueMainCallback(std::function<void()> fn);

        SDL_Window* m_Window = nullptr;
        SDL_WindowID m_WindowId = 0;
        uint32_t m_Width = 0;
        uint32_t m_Height = 0;
        bool m_VSync = true;
        bool m_CloseRequested = false;
        bool m_Resized = false;
        bool m_InPollEvents = false;
        bool m_Borderless = false;
        float m_HitTestHeight = 0.0f;
        float m_HitTestLeftExclude = 0.0f;
        float m_HitTestRightExclude = 0.0f;
        LiveResizeCallback m_LiveResizeCallback;

        std::mutex m_DialogMutex;
        std::vector<std::function<void()>> m_PendingMainCallbacks;
    };

}
