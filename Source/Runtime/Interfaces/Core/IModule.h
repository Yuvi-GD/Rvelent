#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "Runtime/Core/Types.h"
#include "Runtime/Interfaces/Platform/IWindow.h"

namespace Rvelent {

    class EventBus;
    class ServiceRegistry;
    class UpdateScheduler;

    inline constexpr uint32_t kModuleAbiVersion = 1;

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
        std::vector<std::string_view> requiresModules;
        std::vector<std::string_view> requiresInterfaces;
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
        virtual bool IsShippingBuild() const = 0;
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

}
