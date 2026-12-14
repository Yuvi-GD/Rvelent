#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "Runtime/Core/Types.h"
#include "Runtime/Interfaces/Core/IModule.h"

namespace Rvelent {

    /**
     * @brief Manages registration, dependency resolution, ABI verification, and
     *        deterministic lifecycle ordering for Engine Modules and Runtime Plugins.
     */
    class ModuleRegistry {
    public:
        using ModuleFactory = std::function<Scope<IModule>()>;

        void RegisterModule(Scope<IModule> module);
        void RegisterFactory(std::string id, ModuleFactory factory);

        bool HasRegisteredModules() const;
        bool HasModuleId(std::string_view id) const;
        bool HasProvider(std::string_view interfaceName) const;
        Result<void> StartupAll(IModuleHost& host);
        void ShutdownAll(IModuleHost& host);

        std::vector<const ModuleDescriptor*> GetLoadedDescriptors() const;

    private:
        std::vector<Scope<IModule>> m_Pending;
        std::vector<ModuleFactory> m_Factories;
        std::vector<Scope<IModule>> m_ActiveOrder;
    };

}
