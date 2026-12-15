#include "Editor/Panels/OutlinerPanel.h"

#include <algorithm>
#include <cstdio>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Kernel/Services/EventBus.h"
#include "Kernel/KernelHost/RvelentEngine.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"
#include "Runtime/Engine/Scene/SceneSerializer.h"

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

        const auto& pal = EditorTheme::GetPalette();
        ImGui::PushID(static_cast<int>(entt::to_integral(entity)));
        const bool opened = ImGui::TreeNodeEx("##Node", flags, "%s", rowLabel);

        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
            ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{static_cast<uint64_t>(entt::to_integral(entity))});
        }

        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
            const uint32_t id = static_cast<uint32_t>(entt::to_integral(entity));
            ImGui::SetDragDropPayload("RVELENT_ENTITY", &id, sizeof(id));
            ImGui::Text("Move [%s] %s", typeTag, name.c_str());
            ImGui::EndDragDropSource();
        }

        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* preview = ImGui::AcceptDragDropPayload("RVELENT_ENTITY", ImGuiDragDropFlags_AcceptBeforeDelivery)) {
                const entt::entity dragged = static_cast<entt::entity>(*static_cast<const uint32_t*>(preview->Data));
                if (dragged != entity && dragged != sceneRoot) {
                    ImGui::GetWindowDrawList()->AddRect(
                        ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                        EditorTheme::ToCol32(pal.selectionBorder), 3.0f, 0, 1.5f);
                    if (preview->IsDelivery()) {
                        const std::string before = SceneSerializer::SerializeToString(scene);
                        scene.SetParent(dragged, entity);
                        if (ctx.commitSceneUndoFn) {
                            ctx.commitSceneUndoFn("Reparent Entity", before);
                        }
                    }
                }
            }
            ImGui::EndDragDropTarget();
        }

        if (ImGui::BeginPopupContextItem("EntityContextMenu")) {
            if (ImGui::MenuItem("Create Child Entity")) {
                const std::string before = SceneSerializer::SerializeToString(scene);
                const auto child = scene.CreateEntity("Child Entity");
                scene.SetParent(child, entity);
                if (ctx.commitSceneUndoFn) {
                    ctx.commitSceneUndoFn("Create Child Entity", before);
                }
                ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{static_cast<uint64_t>(entt::to_integral(child))});
            }
            if (hier && hier->parent != entt::null && ImGui::MenuItem("Detach to Root")) {
                const std::string before = SceneSerializer::SerializeToString(scene);
                scene.DetachFromParent(entity);
                if (ctx.commitSceneUndoFn) {
                    ctx.commitSceneUndoFn("Detach Entity", before);
                }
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
            const auto& pal = EditorTheme::GetPalette();

            ImGui::SetNextItemWidth(-76.0f);
            ImGui::InputTextWithHint("##Filter", "Search entities...", m_Filter, sizeof(m_Filter));
            ImGui::SameLine();
            if (EditorWidgets::GreenAddButton("+ Add", ImVec2(-1.0f, 0.0f))) {
                EditorWidgets::OpenPopupBelowLastItem("AddEntityPopup");
            }

            if (ImGui::BeginPopup("AddEntityPopup")) {
                auto spawnEmpty = [&]() {
                    const std::string before = SceneSerializer::SerializeToString(scene);
                    const auto e = scene.CreateEntity("Entity");
                    if (ctx.commitSceneUndoFn) {
                        ctx.commitSceneUndoFn("Create Empty Entity", before);
                    }
                    ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{static_cast<uint64_t>(entt::to_integral(e))});
                };
                auto spawnMesh = [&](const char* displayName, const char* meshAssetPath) {
                    const std::string before = SceneSerializer::SerializeToString(scene);
                    const auto e = scene.CreateEntity(displayName);
                    auto& mc = registry.emplace<MeshComponent>(e);
                    mc.assetPath = meshAssetPath;
                    if (ctx.commitSceneUndoFn) {
                        ctx.commitSceneUndoFn(std::string("Create ") + displayName, before);
                    }
                    ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{static_cast<uint64_t>(entt::to_integral(e))});
                };

                std::vector<EditorWidgets::ContextMenuEntry> menu{
                    EditorWidgets::ContextMenuEntry::Header("BASIC"),
                    EditorWidgets::ContextMenuEntry::Item("Empty Entity", spawnEmpty),
                    EditorWidgets::ContextMenuEntry::Sep(),
                    EditorWidgets::ContextMenuEntry::Header("OBJECTS"),
                    EditorWidgets::ContextMenuEntry::SubMenu("Shapes", {
                        EditorWidgets::ContextMenuEntry::Item("Cube",   [&]() { spawnMesh("Cube",   "engine://Meshes/Cube.rmesh"); }),
                        EditorWidgets::ContextMenuEntry::Item("Sphere", [&]() { spawnMesh("Sphere", "engine://Meshes/Sphere.rmesh"); }),
                        EditorWidgets::ContextMenuEntry::Item("Torus",  [&]() { spawnMesh("Torus",  "engine://Meshes/Torus.rmesh"); }),
                        EditorWidgets::ContextMenuEntry::Item("Cone",   [&]() { spawnMesh("Cone",   "engine://Meshes/Cone.rmesh"); }),
                        EditorWidgets::ContextMenuEntry::Item("Plane",  [&]() { spawnMesh("Plane",  "engine://Meshes/Plane.rmesh"); }),
                    }),
                    EditorWidgets::ContextMenuEntry::SubMenu("Lights", {
                        EditorWidgets::ContextMenuEntry::Item("Directional Light", [&]() {
                            const std::string before = SceneSerializer::SerializeToString(scene);
                            const auto e = scene.CreateEntity("Directional Light");
                            registry.get<TransformComponent>(e).rotationEuler = {32.0f, 0.0f, 40.0f};
                            registry.emplace<LightComponent>(e);
                            if (ctx.commitSceneUndoFn) {
                                ctx.commitSceneUndoFn("Create Directional Light", before);
                            }
                            ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{static_cast<uint64_t>(entt::to_integral(e))});
                        }),
                    }),
                    EditorWidgets::ContextMenuEntry::SubMenu("Cinematics", {
                        EditorWidgets::ContextMenuEntry::Item("Camera", [&]() {
                            const std::string before = SceneSerializer::SerializeToString(scene);
                            const auto e = scene.CreateEntity("Camera");
                            registry.emplace<CameraComponent>(e).primary = false;
                            if (ctx.commitSceneUndoFn) {
                                ctx.commitSceneUndoFn("Create Camera", before);
                            }
                            ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{static_cast<uint64_t>(entt::to_integral(e))});
                        }),
                    }),
                };

                if (!ctx.extensionSpawnItems.empty()) {
                    menu.push_back(EditorWidgets::ContextMenuEntry::Sep());
                    menu.push_back(EditorWidgets::ContextMenuEntry::Header("PLUGINS"));
                    for (const auto& item : ctx.extensionSpawnItems) {
                        menu.push_back(EditorWidgets::ContextMenuEntry::Item(item.label, [&scene, &ctx, &item]() {
                            if (item.spawnFn) {
                                const std::string before = SceneSerializer::SerializeToString(scene);
                                item.spawnFn(scene);
                                if (ctx.commitSceneUndoFn) {
                                    ctx.commitSceneUndoFn("Create " + item.label, before);
                                }
                            }
                        }));
                    }
                }

                EditorWidgets::DrawGroupedMenu(menu);
                ImGui::EndPopup();
            }

            ImGui::Separator();

            const entt::entity sceneRoot = scene.EnsureSceneRoot("Scene Root");
            if (const auto* rootTag = registry.try_get<TagComponent>(sceneRoot)) {
                if (EditorTheme::ContainsCaseInsensitive(rootTag->tag, m_Filter)) {
                    ImGui::PushID(static_cast<int>(entt::to_integral(sceneRoot)));
                    const bool rootSelected = (ctx.selectedEntity == sceneRoot);
                    ImGui::PushStyleColor(ImGuiCol_Text, pal.accentHover);
                    char label[160]{};
                    std::snprintf(label, sizeof(label), "[Scene]  %s", rootTag->tag.c_str());
                    if (ImGui::Selectable(label, rootSelected)) {
                        ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{static_cast<uint64_t>(entt::to_integral(sceneRoot))});
                    }
                    ImGui::PopStyleColor();

                    if (ImGui::BeginDragDropTarget()) {
                        if (const ImGuiPayload* preview = ImGui::AcceptDragDropPayload("RVELENT_ENTITY", ImGuiDragDropFlags_AcceptBeforeDelivery)) {
                            const entt::entity dragged = static_cast<entt::entity>(*static_cast<const uint32_t*>(preview->Data));
                            ImGui::GetWindowDrawList()->AddRect(
                                ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                EditorTheme::ToCol32(pal.selectionBorder), 3.0f, 0, 1.5f);
                            if (preview->IsDelivery()) {
                                const std::string before = SceneSerializer::SerializeToString(scene);
                                scene.DetachFromParent(dragged);
                                if (ctx.commitSceneUndoFn) {
                                    ctx.commitSceneUndoFn("Detach Entity to Root", before);
                                }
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

            const float availY = std::max(40.0f, ImGui::GetContentRegionAvail().y);
            ImGui::InvisibleButton("##RootUnparentZone", ImVec2(-1.0f, availY));
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* preview = ImGui::AcceptDragDropPayload("RVELENT_ENTITY", ImGuiDragDropFlags_AcceptBeforeDelivery)) {
                    const entt::entity dragged = static_cast<entt::entity>(*static_cast<const uint32_t*>(preview->Data));
                    ImGui::GetWindowDrawList()->AddRect(
                        ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                        EditorTheme::ToCol32(pal.selectionBorder), 3.0f, 0, 1.5f);
                    if (preview->IsDelivery()) {
                        const std::string before = SceneSerializer::SerializeToString(scene);
                        scene.DetachFromParent(dragged);
                        if (ctx.commitSceneUndoFn) {
                            ctx.commitSceneUndoFn("Detach Entity to Root", before);
                        }
                    }
                }
                ImGui::EndDragDropTarget();
            }

            if (m_PendingDelete != entt::null && m_PendingDelete != sceneRoot) {
                const std::string before = SceneSerializer::SerializeToString(scene);
                if (ctx.selectedEntity == m_PendingDelete) {
                    ctx.selectedEntity = sceneRoot;
                }
                scene.DestroyEntity(m_PendingDelete);
                if (ctx.commitSceneUndoFn) {
                    ctx.commitSceneUndoFn("Delete Entity", before);
                }
            }
        }
        ImGui::End();
    }

}
