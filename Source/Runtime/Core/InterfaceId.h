#pragma once

#include <concepts>
#include <cstdint>
#include <string_view>

#include "Runtime/Core/Hash/Hash.h"

namespace Rvelent {

    template <typename T>
    concept HasStaticInterfaceName = requires {
        { T::GetStaticInterfaceName() } -> std::convertible_to<std::string_view>;
    };

    template <typename T>
    struct InterfaceId {
        static constexpr std::string_view Name() {
            if constexpr (HasStaticInterfaceName<T>) {
                return T::GetStaticInterfaceName();
            } else {
#if defined(_MSC_VER)
                return __FUNCSIG__;
#else
                return __PRETTY_FUNCTION__;
#endif
            }
        }

        static constexpr uint64_t Value() {
            return Hash::String(Name());
        }
    };

}

#define RV_INTERFACE_NAME(TypeName) \
    static constexpr std::string_view GetStaticInterfaceName() { return #TypeName; }
