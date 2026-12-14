#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "Runtime/Core/InterfaceId.h"
#include "Runtime/Core/Types.h"

namespace Rvelent {

    /**
     * @brief Interface-keyed runtime service locator/registry.
     *
     * Allows independent Modules and Plugins to register, lookup, and swap
     * capabilities behind abstract interfaces without modifying RvelentEngine.
     */
    class ServiceRegistry {
    public:
        ServiceRegistry() = default;
        ~ServiceRegistry() { Clear(); }

        ServiceRegistry(const ServiceRegistry&) = delete;
        ServiceRegistry& operator=(const ServiceRegistry&) = delete;

        template <typename TInterface>
        void Register(Scope<TInterface> service) {
            static_assert(std::is_polymorphic_v<TInterface>, "Services must use polymorphic interfaces");
            if (!service) {
                return;
            }
            Ref<TInterface> shared(std::move(service));
            RegisterInternal(
                InterfaceId<TInterface>::Value(),
                std::string(InterfaceId<TInterface>::Name()),
                shared.get(),
                shared);
        }

        template <typename TInterface>
        void RegisterExternal(TInterface* service) {
            static_assert(std::is_polymorphic_v<TInterface>, "Services must use polymorphic interfaces");
            if (!service) {
                return;
            }
            RegisterInternal(
                InterfaceId<TInterface>::Value(),
                std::string(InterfaceId<TInterface>::Name()),
                service,
                nullptr);
        }

        template <typename TInterface>
        void Replace(Scope<TInterface> service) {
            Unregister<TInterface>();
            Register<TInterface>(std::move(service));
        }

        template <typename TInterface>
        void Unregister() {
            UnregisterById(InterfaceId<TInterface>::Value());
        }

        template <typename TInterface>
        bool Has() const {
            return TryGet<TInterface>() != nullptr;
        }

        bool HasByName(std::string_view interfaceName) const;

        template <typename TInterface>
        TInterface* TryGet() const {
            return static_cast<TInterface*>(TryGetRaw(InterfaceId<TInterface>::Value()));
        }

        template <typename TInterface>
        TInterface& Get() const {
            return *TryGet<TInterface>();
        }

        void UnregisterById(uint64_t id);
        std::vector<std::string_view> GetRegisteredNames() const;
        void Clear();

    private:
        struct Entry {
            uint64_t id = 0;
            std::string name;
            void* rawPtr = nullptr;
            std::shared_ptr<void> owned;
        };

        void RegisterInternal(uint64_t id, std::string name, void* rawPtr, std::shared_ptr<void> owned);
        void* TryGetRaw(uint64_t id) const;

        std::vector<Entry> m_Entries;
        std::unordered_map<uint64_t, size_t> m_IndexById;
    };

}
