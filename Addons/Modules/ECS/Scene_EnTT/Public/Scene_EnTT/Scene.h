#pragma once

#include <string_view>
#include <entt/entt.hpp>

namespace Rvelent {

    class Scene {
    public:
        Scene() = default;
        ~Scene() = default;

        entt::entity CreateEntity(std::string_view name = "Entity");
        void DestroyEntity(entt::entity entity);

        bool SetParent(entt::entity child, entt::entity newParent);
        void DetachFromParent(entt::entity child);
        bool IsAncestor(entt::entity candidateAncestor, entt::entity node) const;

        entt::entity EnsureSceneRoot(std::string_view name = "Scene Root");
        entt::entity FindSceneRoot() const;

        entt::registry& GetRegistry() { return m_Registry; }
        const entt::registry& GetRegistry() const { return m_Registry; }

    private:
        void DestroySubtree(entt::entity node);

        entt::registry m_Registry;
    };

}
