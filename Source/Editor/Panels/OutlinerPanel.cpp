#include "Editor/Panels/OutlinerPanel.h"

#include <algorithm>
#include <cstdio>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Runtime/Core/Events/Events.h"
#include "Runtime/Engine/Core/RvelentEngine.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"

namespace Rvelent {

    void OutlinerPanel::DrawEntityNode(EditorContext& ctx, entt::entity entity, entt::entity sceneRoot) {
        auto& scene = ctx.engine->GetActiveScene();
        auto& registry = scene.GetRegistry();
        if (!registry.valid(entity)) {
            return;
        }

        const auto* tag = registry.try_get<TagComponent>(entity);
        const std::string& name = tag ? tag->tag : std::string("Entity");
        const auto* hier = registry.try_get<HierarchyComponent>(entity);
        const bool hasChildren = (hier != nullptr && hier->firstChild != entt::null);

        if (m_Filter[0] != '\0' && !EditorTheme::ContainsCaseInsensitive(name, m_Filter) && !hasChildren) {
            return;
        }

        const char* typeTag = "Entity";
        if (registry.all_of<CameraComponent>(entity)) typeTag = "Camera";
        else if (registry.all_of<LightComponent>(entity)) typeTag = "Light";
        else if (registry.all_of<MeshComponent>(entity)) typeTag = "Mesh";

        char rowLabel[192]{};
        std::snprintf(rowLabel, sizeof(rowLabel), "[%s]  %s", typeTag, name.c_str());

        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DefaultOpen;
        if (!hasChildren) {
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
        }
        if (ctx.selectedEntity == entity) {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        ImGui::PushID(static_cast<int>(entt::to_integral(entity)));
        const bool opened = ImGui::TreeNodeEx("##Node", flags, "%s", rowLabel);

        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
            ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{entity});
        }

        // Drag-and-drop reparenting source
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
            const uint32_t id = static_cast<uint32_t>(entt::to_integral(entity));
            ImGui::SetDragDropPayload("RVELENT_ENTITY", &id, sizeof(id));
            ImGui::Text("Move [%s] %s", typeTag, name.c_str());
            ImGui::EndDragDropSource();
        }

        // Drop onto entity to make it parent
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* preview = ImGui::AcceptDragDropPayload("RVELENT_ENTITY", ImGuiDragDropFlags_AcceptBeforeDelivery)) {
                const entt::entity dragged = static_cast<entt::entity>(*static_cast<const uint32_t*>(preview->Data));
                if (dragged != entity && dragged != sceneRoot) {
                    ImGui::GetWindowDrawList()->AddRect(
                        ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                        IM_COL32(60, 175, 255, 255), 3.0f, 0, 1.5f);
                    if (preview->IsDelivery()) {
                        scene.SetParent(dragged, entity);
                    }
                }
            }
            ImGui::EndDragDropTarget();
        }

        if (ImGui::BeginPopupContextItem("EntityContextMenu")) {
            if (ImGui::MenuItem("Create Child Entity")) {
                const auto child = scene.CreateEntity("Child Entity");
                scene.SetParent(child, entity);
                ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{child});
            }
            if (hier && hier->parent != entt::null && ImGui::MenuItem("Detach to Root")) {
                scene.DetachFromParent(entity);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete")) {
                m_PendingDelete = entity;
            }
            ImGui::EndPopup();
        }

        if (opened && hasChildren) {
            entt::entity child = hier->firstChild;
            while (child != entt::null && registry.valid(child)) {
                const auto* childHier = registry.try_get<HierarchyComponent>(child);
                const entt::entity next = childHier ? childHier->nextSibling : entt::null;
                DrawEntityNode(ctx, child, sceneRoot);
                child = next;
            }
            ImGui::TreePop();
        }

        ImGui::PopID();
    }

    void OutlinerPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open || !ctx.engine) {
            return;
        }
        m_PendingDelete = entt::null;

        if (ImGui::Begin("Outliner", &m_Open)) {
            auto& scene = ctx.engine->GetActiveScene();
            auto& registry = scene.GetRegistry();

            ImGui::SetNextItemWidth(-76.0f);
            ImGui::InputTextWithHint("##Filter", "Search entities...", m_Filter, sizeof(m_Filter));
            ImGui::SameLine();
            if (EditorWidgets::GreenAddButton("+ Add", ImVec2(-1.0f, 0.0f))) {
                const auto e = scene.CreateEntity("Entity");
                ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{e});
            }
            ImGui::Separator();

            // Pinned Scene Root (also acts as drop target to unparent entities to top level)
            const entt::entity sceneRoot = scene.EnsureSceneRoot("Scene Root");
            if (const auto* rootTag = registry.try_get<TagComponent>(sceneRoot)) {
                if (EditorTheme::ContainsCaseInsensitive(rootTag->tag, m_Filter)) {
                    ImGui::PushID(static_cast<int>(entt::to_integral(sceneRoot)));
                    const bool rootSelected = (ctx.selectedEntity == sceneRoot);
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.78f, 1.0f, 1.0f));
                    char label[160]{};
                    std::snprintf(label, sizeof(label), "[Scene]  %s", rootTag->tag.c_str());
                    if (ImGui::Selectable(label, rootSelected)) {
                        ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{sceneRoot});
                    }
                    ImGui::PopStyleColor();

                    if (ImGui::BeginDragDropTarget()) {
                        if (const ImGuiPayload* preview = ImGui::AcceptDragDropPayload("RVELENT_ENTITY", ImGuiDragDropFlags_AcceptBeforeDelivery)) {
                            const entt::entity dragged = static_cast<entt::entity>(*static_cast<const uint32_t*>(preview->Data));
                            ImGui::GetWindowDrawList()->AddRect(
                                ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                IM_COL32(60, 175, 255, 255), 3.0f, 0, 1.5f);
                            if (preview->IsDelivery()) {
                                scene.DetachFromParent(dragged);
                            }
                        }
                        ImGui::EndDragDropTarget();
                    }
                    ImGui::PopID();
                }
            }
            ImGui::Separator();

            auto view = registry.view<TagComponent>();
            for (auto it = view.rbegin(); it != view.rend(); ++it) {
                const entt::entity entity = *it;
                if (entity == sceneRoot) {
                    continue;
                }
                const auto* hier = registry.try_get<HierarchyComponent>(entity);
                if (!hier || hier->parent == entt::null) {
                    DrawEntityNode(ctx, entity, sceneRoot);
                }
            }

            // Remaining space below hierarchy acts as unparent drop target to move back to root
            const float availY = std::max(40.0f, ImGui::GetContentRegionAvail().y);
            ImGui::InvisibleButton("##RootUnparentZone", ImVec2(-1.0f, availY));
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* preview = ImGui::AcceptDragDropPayload("RVELENT_ENTITY", ImGuiDragDropFlags_AcceptBeforeDelivery)) {
                    const entt::entity dragged = static_cast<entt::entity>(*static_cast<const uint32_t*>(preview->Data));
                    ImGui::GetWindowDrawList()->AddRect(
                        ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                        IM_COL32(60, 175, 255, 160), 3.0f, 0, 1.5f);
                    if (preview->IsDelivery()) {
                        scene.DetachFromParent(dragged);
                    }
                }
                ImGui::EndDragDropTarget();
            }

            if (m_PendingDelete != entt::null && m_PendingDelete != sceneRoot) {
                if (ctx.selectedEntity == m_PendingDelete) {
                    ctx.selectedEntity = sceneRoot;
                }
                scene.DestroyEntity(m_PendingDelete);
            }
        }
        ImGui::End();
    }

}
