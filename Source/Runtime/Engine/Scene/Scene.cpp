#include "Runtime/Engine/Scene/Scene.h"
#include "Runtime/Engine/Scene/Components.h"

namespace Rvelent {

    entt::entity Scene::CreateEntity(std::string_view name) {
        const auto entity = m_Registry.create();
        m_Registry.emplace<TagComponent>(entity, std::string(name));
        m_Registry.emplace<TransformComponent>(entity);
        return entity;
    }

    void Scene::DestroyEntity(entt::entity entity) {
        if (m_Registry.valid(entity)) {
            m_Registry.destroy(entity);
        }
    }

    entt::entity Scene::FindSceneRoot() const {
        auto view = m_Registry.view<SceneSettingsComponent>();
        if (view.begin() != view.end()) {
            return *view.begin();
        }
        return entt::null;
    }

    entt::entity Scene::EnsureSceneRoot(std::string_view name) {
        if (const entt::entity existing = FindSceneRoot(); existing != entt::null) {
            return existing;
        }
        const auto root = CreateEntity(name);
        m_Registry.emplace<SceneSettingsComponent>(root);
        return root;
    }

}
