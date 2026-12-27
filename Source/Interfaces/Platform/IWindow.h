#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "Kernel/InterfaceId.h"
#include "Kernel/Types.h"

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
     * @brief Abstract OS window interface (ApplicationCore).
     */
    class IWindow {
    public:
        RV_INTERFACE_NAME(IWindow)
        using RawEventHook = std::function<void(const void* nativeEvent)>;
        using LiveResizeCallback = std::function<void(uint32_t width, uint32_t height)>;
        using FileDialogCallback = std::function<void(const std::vector<std::filesystem::path>& selectedPaths)>;

        virtual ~IWindow() = default;

        virtual void PollEvents(const RawEventHook& hook = nullptr) = 0;
        virtual void SetLiveResizeCallback(LiveResizeCallback callback) = 0;

        virtual void OpenFileDialog(
            const std::vector<FileDialogFilter>& filters,
            const std::filesystem::path& defaultLocation,
            bool allowMultiple,
            FileDialogCallback callback) = 0;

        virtual void OpenFolderDialog(
            const std::filesystem::path& defaultLocation,
            FileDialogCallback callback) = 0;

        virtual uint32_t GetWidth() const = 0;
        virtual uint32_t GetHeight() const = 0;
        virtual float GetDisplayScale() const = 0;

        virtual void* GetNativeWindow() const = 0;
        virtual void* GetNativeHandle() const = 0;

        virtual void SetVSync(bool enabled) = 0;
        virtual bool IsVSync() const = 0;
        virtual void RequestClose() = 0;
        virtual bool IsCloseRequested() const = 0;
        virtual void Minimize() = 0;
        virtual void ToggleMaximize() = 0;
        virtual bool IsMaximized() const = 0;
        virtual void SetTitleBarHitTest(float heightPx, float leftExcludePx, float rightExcludePx) = 0;
        virtual bool WasResized() const = 0;
        virtual void ClearResizedFlag() = 0;
    };

}
