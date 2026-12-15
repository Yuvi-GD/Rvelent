#include "Editor/Panels/OutlinerPanel.h"

#include <algorithm>
#include <cstdio>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Kernel/KernelHost/RvelentEngine.h"
#include "Kernel/Services/EventBus.h"

namespace Rvelent {

    void OutlinerPanel::DrawEntityNode(EditorContext& ctx, EntityId entity, EntityId sceneRoot) {
        IWorldService* world = ctx.world;
        if (!world || !world->IsValid(entity)) {
            return;
        }

        const std::string name = world->GetTag(entity);
        const std::vector<EntityId> children = world->GetChildren(entity);
        const bool hasChildren = !children.empty();

        if (m_Filter[0] != '\0' && !EditorTheme::ContainsCaseInsensitive(name, m_Filter) && !hasChildren) {
            return;
        }

        const char* typeTag = "Entity";
        if (world->HasComponent(entity, ComponentKind::Camera)) typeTag = "Camera";
        else if (world->HasComponent(entity, ComponentKind::Light)) typeTag = "Light";
        else if (world->HasComponent(entity, ComponentKind::Mesh)) typeTag = "Mesh";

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
        ImGui::PushID(static_cast<int>(entity & 0x7FFFFFFFULL));
        const bool opened = ImGui::TreeNodeEx("##Node", flags, "%s", rowLabel);

        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
            ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{entity});
        }

        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
            const uint64_t id = entity;
            ImGui::SetDragDropPayload("RVELENT_ENTITY", &id, sizeof(id));
            ImGui::Text("Move [%s] %s", typeTag, name.c_str());
            ImGui::EndDragDropSource();
        }

        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* preview = ImGui::AcceptDragDropPayload("RVELENT_ENTITY", ImGuiDragDropFlags_AcceptBeforeDelivery)) {
                const EntityId dragged = *static_cast<const EntityId*>(preview->Data);
                if (dragged != entity && dragged != sceneRoot) {
                    ImGui::GetWindowDrawList()->AddRect(
                        ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                        EditorTheme::ToCol32(pal.selectionBorder), 3.0f, 0, 1.5f);
                    if (preview->IsDelivery()) {
                        const std::string before = world->SerializeToString();
                        world->SetParent(dragged, entity);
                        if (ctx.commitSceneUndoFn) {
                            ctx.commitSceneUndoFn("Reparent Entity", before);
                        }
                    }
                }
            }
            ImGui::EndDragDropTarget();
        }

        const HierarchyData hier = world->GetHierarchy(entity);
        if (ImGui::BeginPopupContextItem("EntityContextMenu")) {
            if (ImGui::MenuItem("Create Child Entity")) {
                const std::string before = world->SerializeToString();
                const EntityId child = world->CreateEntity("Child Entity");
                world->SetParent(child, entity);
                if (ctx.commitSceneUndoFn) {
                    ctx.commitSceneUndoFn("Create Child Entity", before);
                }
                ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{child});
            }
            if (hier.parent != kNullEntity && ImGui::MenuItem("Detach to Root")) {
                const std::string before = world->SerializeToString();
                world->DetachFromParent(entity);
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
            for (const EntityId child : children) {
                DrawEntityNode(ctx, child, sceneRoot);
            }
            ImGui::TreePop();
        }

        ImGui::PopID();
    }

    void OutlinerPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open || !ctx.engine) {
            return;
        }
        m_PendingDelete = kNullEntity;

        if (ImGui::Begin("Outliner", &m_Open)) {
            IWorldService* world = ctx.world;
            if (!world) {
                ImGui::TextDisabled("No active world framework (enable Scene_EnTT in Add-ons).");
                ImGui::End();
                return;
            }

            const auto& pal = EditorTheme::GetPalette();

            ImGui::SetNextItemWidth(-76.0f);
            ImGui::InputTextWithHint("##Filter", "Search entities...", m_Filter, sizeof(m_Filter));
            ImGui::SameLine();
            if (EditorWidgets::GreenAddButton("+ Add", ImVec2(-1.0f, 0.0f))) {
                EditorWidgets::OpenPopupBelowLastItem("AddEntityPopup");
            }

            if (ImGui::BeginPopup("AddEntityPopup")) {
                auto spawnEmpty = [&]() {
                    const std::string before = world->SerializeToString();
                    const EntityId e = world->CreateEntity("Entity");
                    if (ctx.commitSceneUndoFn) {
                        ctx.commitSceneUndoFn("Create Empty Entity", before);
                    }
                    ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{e});
                };
                auto spawnMesh = [&](const char* displayName, const char* meshAssetPath) {
                    const std::string before = world->SerializeToString();
                    const EntityId e = world->CreateEntity(displayName);
                    world->AddComponent(e, ComponentKind::Mesh);
                    MeshComponentData mc;
                    mc.assetPath = meshAssetPath;
                    world->SetMesh(e, mc);
                    if (ctx.commitSceneUndoFn) {
                        ctx.commitSceneUndoFn(std::string("Create ") + displayName, before);
                    }
                    ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{e});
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
                            const std::string before = world->SerializeToString();
                            const EntityId e = world->CreateEntity("Directional Light");
                            TransformData tr;
                            tr.rotationEuler = {32.0f, 0.0f, 40.0f};
                            world->SetTransform(e, tr);
                            world->AddComponent(e, ComponentKind::Light);
                            if (ctx.commitSceneUndoFn) {
                                ctx.commitSceneUndoFn("Create Directional Light", before);
                            }
                            ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{e});
                        }),
                    }),
                    EditorWidgets::ContextMenuEntry::SubMenu("Cinematics", {
                        EditorWidgets::ContextMenuEntry::Item("Camera", [&]() {
                            const std::string before = world->SerializeToString();
                            const EntityId e = world->CreateEntity("Camera");
                            world->AddComponent(e, ComponentKind::Camera);
                            CameraComponentData cam;
                            cam.primary = false;
                            world->SetCamera(e, cam);
                            if (ctx.commitSceneUndoFn) {
                                ctx.commitSceneUndoFn("Create Camera", before);
                            }
                            ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{e});
                        }),
                    }),
                };

                if (!ctx.extensionSpawnItems.empty()) {
                    menu.push_back(EditorWidgets::ContextMenuEntry::Sep());
                    menu.push_back(EditorWidgets::ContextMenuEntry::Header("PLUGINS"));
                    for (const auto& item : ctx.extensionSpawnItems) {
                        menu.push_back(EditorWidgets::ContextMenuEntry::Item(item.label, [world, &ctx, &item]() {
                            if (item.spawnFn) {
                                const std::string before = world->SerializeToString();
                                item.spawnFn(*world);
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

            const EntityId sceneRoot = world->EnsureSceneRoot("Scene Root");
            const std::string rootTag = world->GetTag(sceneRoot);
            if (!rootTag.empty() && EditorTheme::ContainsCaseInsensitive(rootTag, m_Filter)) {
                ImGui::PushID(static_cast<int>(sceneRoot & 0x7FFFFFFFULL));
                const bool rootSelected = (ctx.selectedEntity == sceneRoot);
                ImGui::PushStyleColor(ImGuiCol_Text, pal.accentHover);
                char label[160]{};
                std::snprintf(label, sizeof(label), "[Scene]  %s", rootTag.c_str());
                if (ImGui::Selectable(label, rootSelected)) {
                    ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{sceneRoot});
                }
                ImGui::PopStyleColor();

                if (ImGui::BeginDragDropTarget()) {
                    if (const ImGuiPayload* preview = ImGui::AcceptDragDropPayload("RVELENT_ENTITY", ImGuiDragDropFlags_AcceptBeforeDelivery)) {
                        const EntityId dragged = *static_cast<const EntityId*>(preview->Data);
                        ImGui::GetWindowDrawList()->AddRect(
                            ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                            EditorTheme::ToCol32(pal.selectionBorder), 3.0f, 0, 1.5f);
                        if (preview->IsDelivery()) {
                            const std::string before = world->SerializeToString();
                            world->DetachFromParent(dragged);
                            if (ctx.commitSceneUndoFn) {
                                ctx.commitSceneUndoFn("Detach Entity to Root", before);
                            }
                        }
                    }
                    ImGui::EndDragDropTarget();
                }
                ImGui::PopID();
            }
            ImGui::Separator();

            for (const EntityId entity : world->GetRootEntities()) {
                DrawEntityNode(ctx, entity, sceneRoot);
            }

            const float availY = std::max(40.0f, ImGui::GetContentRegionAvail().y);
            ImGui::InvisibleButton("##RootUnparentZone", ImVec2(-1.0f, availY));
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* preview = ImGui::AcceptDragDropPayload("RVELENT_ENTITY", ImGuiDragDropFlags_AcceptBeforeDelivery)) {
                    const EntityId dragged = *static_cast<const EntityId*>(preview->Data);
                    ImGui::GetWindowDrawList()->AddRect(
                        ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                        EditorTheme::ToCol32(pal.selectionBorder), 3.0f, 0, 1.5f);
                    if (preview->IsDelivery()) {
                        const std::string before = world->SerializeToString();
                        world->DetachFromParent(dragged);
                        if (ctx.commitSceneUndoFn) {
                            ctx.commitSceneUndoFn("Detach Entity to Root", before);
                        }
                    }
                }
                ImGui::EndDragDropTarget();
            }

            if (m_PendingDelete != kNullEntity && m_PendingDelete != sceneRoot) {
                const std::string before = world->SerializeToString();
                if (ctx.selectedEntity == m_PendingDelete) {
                    ctx.selectedEntity = sceneRoot;
                }
                world->DestroyEntity(m_PendingDelete);
                if (ctx.commitSceneUndoFn) {
                    ctx.commitSceneUndoFn("Delete Entity", before);
                }
            }
        }
        ImGui::End();
    }

}
