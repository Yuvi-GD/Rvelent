#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "Core/Export.h"
#include "Core/Types.h"

namespace Rvelent {

    struct WindowProps {
        std::string title = "Rvelent Engine";
        uint32_t width = 1600;
        uint32_t height = 900;
        bool vsync = true;
        bool borderless = false;
    };

    struct FileDialogFilter {
        std::string name;    // e.g. "3D Models"
        std::string pattern; // e.g. "gltf;glb"
    };

    /**
     * @brief Core OS window wrapper. SDL3 headers stay strictly private inside PlatformWindow.cpp.
     */
    class PlatformWindow {
    public:
        using RawEventHook = std::function<void(const void* nativeEvent)>;
        using LiveResizeCallback = std::function<void(uint32_t width, uint32_t height)>;
        using FileDialogCallback = std::function<void(const std::vector<std::filesystem::path>& selectedPaths)>;

        RV_API explicit PlatformWindow(const WindowProps& props);
        RV_API ~PlatformWindow();

        PlatformWindow(const PlatformWindow&) = delete;
        PlatformWindow& operator=(const PlatformWindow&) = delete;

        RV_API void PollEvents(const RawEventHook& hook = nullptr);
        void SetLiveResizeCallback(LiveResizeCallback callback) { m_LiveResizeCallback = std::move(callback); }

        RV_API void OpenFileDialog(
            const std::vector<FileDialogFilter>& filters,
            const std::filesystem::path& defaultLocation,
            bool allowMultiple,
            FileDialogCallback callback);

        RV_API void OpenFolderDialog(
            const std::filesystem::path& defaultLocation,
            FileDialogCallback callback);

        uint32_t GetWidth() const { return m_Width; }
        uint32_t GetHeight() const { return m_Height; }
        RV_API float GetDisplayScale() const;

        void* GetNativeWindow() const { return m_Window; }
        RV_API void* GetNativeHandle() const;

        void SetVSync(bool enabled) { m_VSync = enabled; }
        bool IsVSync() const { return m_VSync; }
        void RequestClose() { m_CloseRequested = true; }
        bool IsCloseRequested() const { return m_CloseRequested; }
        RV_API void Minimize();
        RV_API void ToggleMaximize();
        RV_API bool IsMaximized() const;
        void SetTitleBarHitTest(float heightPx, float leftExcludePx, float rightExcludePx) {
            m_HitTestHeight = heightPx;
            m_HitTestLeftExclude = leftExcludePx;
            m_HitTestRightExclude = rightExcludePx;
        }
        bool WasResized() const { return m_Resized; }
        void ClearResizedFlag() { m_Resized = false; }

    private:
        void EnqueueMainCallback(std::function<void()> fn);

        void* m_Window = nullptr;
        uint32_t m_WindowId = 0;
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
        friend struct PlatformWindowImpl;
    };

}
