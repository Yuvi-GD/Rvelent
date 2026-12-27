#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "Core/Export.h"
#include "Core/Types.h"
#include "Core/Platform/PlatformWindow.h"

namespace Rvelent {

    class EventBus;
    class PlatformInput;
    class PlatformWindow;
    class ServiceRegistry;
    class UpdateScheduler;

    inline constexpr uint32_t kModuleAbiVersion = 2;
    inline constexpr uint32_t kModuleMagic = 0x52564D44u; // 'RVMD'
    inline constexpr uint32_t kEngineSdkVersion = 0x000100u; // 0.1.0
#if defined(NDEBUG)
    inline constexpr bool kModuleIsDebugBuild = false;
#else
    inline constexpr bool kModuleIsDebugBuild = true;
#endif

    consteval uint64_t ComputeToolchainFingerprint() {
        uint64_t h = 14695981039346656037ull;
        auto mix = [&](uint64_t v) {
            h ^= v;
            h *= 1099511628211ull;
        };
#if defined(_MSC_VER)
        mix(1);
        mix(_MSC_VER / 100);
#elif defined(__clang__)
        mix(2);
        mix(__clang_major__);
#elif defined(__GNUC__)
        mix(3);
        mix(__GNUC__);
#endif
        mix(sizeof(void*));
#if defined(_DLL)
        mix(1);
#else
        mix(0);
#endif
        mix(kModuleIsDebugBuild ? 1u : 0u);
        return h;
    }

    inline constexpr uint64_t kToolchainFingerprint = ComputeToolchainFingerprint();

    enum class BootStage : uint8_t {
        Uninitialized = 0,
        CoreReady,
        ConfigReady,
        ModulesLoaded,
        ServicesReady,
        AssetsReady,
        Running,
        ShuttingDown
    };

    enum class ModuleScope : uint8_t {
        EngineRuntime = 0, // Core platform/render/audio/physics/asset backend
        GameRuntime,       // Game/project feature plugin allowed in Shipping builds
        EditorOnly,        // Editor extensions/tooling (stripped from Shipping)
        DeveloperOnly      // Profiling/debug tools (stripped from Shipping)
    };

    struct ModuleDescriptor {
        uint32_t abiVersion = kModuleAbiVersion;
        std::string_view id;
        std::string_view displayName;
        std::string_view version = "0.1.0";
        ModuleScope scope = ModuleScope::EngineRuntime;
        std::vector<std::string_view> provides;
        std::vector<std::string_view> dependsOn;
    };

    /**
     * @brief Scoped host interface passed to Modules during Startup/Shutdown.
     * Prevents Modules and Plugins from reaching into RvelentEngine internals directly.
     */
    class IModuleHost {
    public:
        virtual ~IModuleHost() = default;

        virtual ServiceRegistry& GetServices() = 0;
        virtual UpdateScheduler& GetScheduler() = 0;
        virtual EventBus& GetEventBus() = 0;
        virtual const WindowProps& GetBootWindowProps() const = 0;
        virtual PlatformWindow* GetPlatformWindow() const = 0;
        virtual PlatformInput* GetPlatformInput() const = 0;
        virtual bool IsShippingBuild() const = 0;
        virtual bool IsHeadlessBoot() const = 0;
    };

    /**
     * @brief Contract implemented by every swappable Engine Module or Game Plugin.
     */
    class IModule {
    public:
        virtual ~IModule() = default;

        virtual const ModuleDescriptor& GetDescriptor() const = 0;
        virtual Result<void> Startup(IModuleHost& host) = 0;
        virtual void Shutdown(IModuleHost& host) = 0;
    };

    /**
     * @brief Versioned C ABI handshake exported by external dynamic .rmodule / .rplugin binaries.
     */
    struct ModuleBinaryExport {
        uint32_t magic = kModuleMagic;
        uint32_t abiVersion = kModuleAbiVersion;
        uint32_t sdkVersion = kEngineSdkVersion;
        uint64_t toolchainFingerprint = kToolchainFingerprint;
        bool isDebugBuild = kModuleIsDebugBuild;
        const char* moduleId = nullptr;
        IModule* (*createModuleFn)() = nullptr;
        void (*destroyModuleFn)(IModule*) = nullptr;
    };

}

#define RV_EXPORT_DYNAMIC_MODULE(ModuleClass, ModuleIdStr)                                  \
    extern "C" RV_EXPORT const ::Rvelent::ModuleBinaryExport* RvelentExportModule() {       \
        static const ::Rvelent::ModuleBinaryExport kExport{                                 \
            .magic = ::Rvelent::kModuleMagic,                                               \
            .abiVersion = ::Rvelent::kModuleAbiVersion,                                     \
            .sdkVersion = ::Rvelent::kEngineSdkVersion,                                     \
            .toolchainFingerprint = ::Rvelent::kToolchainFingerprint,                       \
            .isDebugBuild = ::Rvelent::kModuleIsDebugBuild,                                 \
            .moduleId = ModuleIdStr,                                                        \
            .createModuleFn = []() -> ::Rvelent::IModule* { return new ModuleClass(); },    \
            .destroyModuleFn = [](::Rvelent::IModule* mod) { delete mod; }                  \
        };                                                                                  \
        return &kExport;                                                                    \
    }
