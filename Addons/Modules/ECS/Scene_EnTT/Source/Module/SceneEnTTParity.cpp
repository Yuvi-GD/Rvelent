#include "Scene_EnTT/SceneEnTTParity.h"

#include <entt/entt.hpp>

#include "Scene_EnTT/Components.h"

namespace Rvelent {

    namespace {
        // Force MSVC to emit the EnTT sequential type-index generator inside
        // Scene_EnTT.dll so downstream ENTT_API imports resolve to one definition.
        [[maybe_unused]] const entt::id_type kTypeIndexSeed = entt::internal::type_index::next();
    }

    uint64_t SceneEnTTTagComponentTypeHash() {
        return static_cast<uint64_t>(entt::type_hash<TagComponent>::value());
    }

    uint64_t SceneEnTTTransformComponentTypeHash() {
        return static_cast<uint64_t>(entt::type_hash<TransformComponent>::value());
    }

    uint64_t SceneEnTTHierarchyComponentTypeHash() {
        return static_cast<uint64_t>(entt::type_hash<HierarchyComponent>::value());
    }

} // namespace Rvelent
