#pragma once

#include <cstdint>

namespace Rvelent {

    /**
     * @brief EnTT type-hash values computed inside the Scene_EnTT module binary.
     *
     * Stack add-ons that link Scene_EnTT directly compare their own
     * entt::type_hash<T>::value() results with these values to detect
     * toolchain or header mismatches across DLL boundaries before sharing
     * entity registries.
     */
    uint64_t SceneEnTTTagComponentTypeHash();
    uint64_t SceneEnTTTransformComponentTypeHash();
    uint64_t SceneEnTTHierarchyComponentTypeHash();

} // namespace Rvelent
