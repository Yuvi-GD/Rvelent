#pragma once

#include <expected>
#include <memory>
#include <string>
#include <string_view>

namespace Rvelent {

    struct Error {
        std::string message;
        int code = -1;
    };

    template <typename T>
    using Result = std::expected<T, Error>;

    template <typename T>
    using Scope = std::unique_ptr<T>;

    template <typename T, typename... Args>
    constexpr Scope<T> CreateScope(Args&&... args) {
        return std::make_unique<T>(std::forward<Args>(args)...);
    }

    template <typename T>
    using Ref = std::shared_ptr<T>;

    template <typename T, typename... Args>
    constexpr Ref<T> CreateRef(Args&&... args) {
        return std::make_shared<T>(std::forward<Args>(args)...);
    }

}
