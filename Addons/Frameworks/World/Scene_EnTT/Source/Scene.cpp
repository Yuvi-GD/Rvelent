#include "Addons/Frameworks/World/Scene_EnTT/Source/Scene.h"
#include "Addons/Frameworks/World/Scene_EnTT/Source/Components.h"

namespace Rvelent {

    entt::entity Scene::CreateEntity(std::string_view name) {
        const auto entity = m_Registry.create();
        m_Registry.emplace<TagComponent>(entity, std::string(name));
        m_Registry.emplace<TransformComponent>(entity);
        m_Registry.emplace<HierarchyComponent>(entity);
        return entity;
    }

    bool Scene::IsAncestor(entt::entity candidateAncestor, entt::entity node) const {
        if (candidateAncestor == entt::null || node == entt::null) {
            return false;
        }
        entt::entity cur = node;
        while (cur != entt::null && m_Registry.valid(cur)) {
            if (cur == candidateAncestor) {
                return true;
            }
            const auto* hier = m_Registry.try_get<HierarchyComponent>(cur);
            cur = hier ? hier->parent : entt::null;
        }
        return false;
    }

    void Scene::DetachFromParent(entt::entity child) {
        if (!m_Registry.valid(child)) {
            return;
        }
        auto* childHier = m_Registry.try_get<HierarchyComponent>(child);
        if (!childHier || childHier->parent == entt::null) {
            return;
        }

        const entt::entity oldParent = childHier->parent;
        auto* parentHier = m_Registry.valid(oldParent) ? m_Registry.try_get<HierarchyComponent>(oldParent) : nullptr;

        if (childHier->prevSibling != entt::null && m_Registry.valid(childHier->prevSibling)) {
            if (auto* prev = m_Registry.try_get<HierarchyComponent>(childHier->prevSibling)) {
                prev->nextSibling = childHier->nextSibling;
            }
        }
        if (childHier->nextSibling != entt::null && m_Registry.valid(childHier->nextSibling)) {
            if (auto* next = m_Registry.try_get<HierarchyComponent>(childHier->nextSibling)) {
                next->prevSibling = childHier->prevSibling;
            }
        }

        if (parentHier) {
            if (parentHier->firstChild == child) {
                parentHier->firstChild = childHier->nextSibling;
            }
            if (parentHier->lastChild == child) {
                parentHier->lastChild = childHier->prevSibling;
            }
            if (parentHier->childrenCount > 0) {
                --parentHier->childrenCount;
            }
        }

        childHier->parent = entt::null;
        childHier->prevSibling = entt::null;
        childHier->nextSibling = entt::null;
    }

    bool Scene::SetParent(entt::entity child, entt::entity newParent) {
        if (!m_Registry.valid(child) || child == newParent) {
            return false;
        }
        if (newParent != entt::null && (!m_Registry.valid(newParent) || IsAncestor(child, newParent))) {
            return false;
        }

        auto& childHier = m_Registry.get_or_emplace<HierarchyComponent>(child);
        if (childHier.parent == newParent) {
            return true;
        }

        DetachFromParent(child);
        if (newParent == entt::null) {
            return true;
        }

        auto& parentHier = m_Registry.get_or_emplace<HierarchyComponent>(newParent);
        childHier.parent = newParent;
        childHier.prevSibling = parentHier.lastChild;
        childHier.nextSibling = entt::null;

        if (parentHier.lastChild != entt::null && m_Registry.valid(parentHier.lastChild)) {
            if (auto* tail = m_Registry.try_get<HierarchyComponent>(parentHier.lastChild)) {
                tail->nextSibling = child;
            }
        } else {
            parentHier.firstChild = child;
        }

        parentHier.lastChild = child;
        ++parentHier.childrenCount;
        return true;
    }

    void Scene::DestroySubtree(entt::entity node) {
        if (!m_Registry.valid(node)) {
            return;
        }
        if (const auto* hier = m_Registry.try_get<HierarchyComponent>(node)) {
            entt::entity child = hier->firstChild;
            while (child != entt::null) {
                const auto* ch = m_Registry.try_get<HierarchyComponent>(child);
                const entt::entity next = ch ? ch->nextSibling : entt::null;
                DestroySubtree(child);
                child = next;
            }
        }
        m_Registry.destroy(node);
    }

    void Scene::DestroyEntity(entt::entity entity) {
        if (!m_Registry.valid(entity)) {
            return;
        }
        DetachFromParent(entity);
        DestroySubtree(entity);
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
