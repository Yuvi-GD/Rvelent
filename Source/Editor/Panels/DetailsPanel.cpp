#include "Editor/Panels/DetailsPanel.h"

#include <algorithm>
#include <cstdio>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Assets/AssetManager.h"
#include "Runtime/Engine/Assets/Mesh.h"
#include "Runtime/Engine/Core/RvelentEngine.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"
#include "Runtime/Engine/Scene/SceneSerializer.h"

namespace Rvelent {

    void DetailsPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open || !ctx.engine) {
            return;
        }

        if (ImGui::Begin("Details", &m_Open)) {
            auto& scene = ctx.engine->GetActiveScene();
            auto& registry = scene.GetRegistry();
            const auto& pal = EditorTheme::GetPalette();

            if (ctx.selectedEntity != m_LastEntity) {
                m_LastEntity = ctx.selectedEntity;
                m_SelectedComponent = ComponentFilter::All;
                ctx.activeSceneEditBaseline.clear();
            }

            auto captureBaselineOnActivate = [&]() {
                if (ImGui::IsItemActivated()) {
                    ctx.activeSceneEditBaseline = SceneSerializer::SerializeToString(scene);
                }
            };

            auto commitOnDeactivate = [&](const char* actionLabel) {
                if (ImGui::IsItemDeactivatedAfterEdit() && !ctx.activeSceneEditBaseline.empty()) {
                    if (ctx.commitSceneUndoFn) {
                        ctx.commitSceneUndoFn(actionLabel, ctx.activeSceneEditBaseline);
                    }
                    ctx.activeSceneEditBaseline.clear();
                }
            };

            if (ctx.selectedEntity != entt::null && registry.valid(ctx.selectedEntity)) {
                ImGui::PushID(static_cast<int>(entt::to_integral(ctx.selectedEntity)));
                const bool isSceneRoot = registry.all_of<SceneSettingsComponent>(ctx.selectedEntity);

                // Top Row: Name + Undo + Green + Add (non-SceneRoot)
                const float rightReserve = isSceneRoot ? 66.0f : 142.0f;
                auto* tag = registry.try_get<TagComponent>(ctx.selectedEntity);
                if (tag) {
                    char buf[128]{};
                    std::snprintf(buf, sizeof(buf), "%s", tag->tag.c_str());
                    ImGui::SetNextItemWidth(-rightReserve);
                    if (ImGui::InputText("##EntityName", buf, sizeof(buf))) {
                        tag->tag = buf;
                    }
                    captureBaselineOnActivate();
                    commitOnDeactivate("Rename Entity");
                }

                ImGui::SameLine();
                const bool canUndo = ctx.commandHistory.CanUndo();
                if (!canUndo) ImGui::BeginDisabled();
                if (ImGui::Button("Undo", ImVec2(58.0f, 0.0f)) && ctx.undoFn) {
                    ctx.undoFn();
                }
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && canUndo) {
                    ImGui::SetTooltip("Undo: %s (Ctrl+Z)", ctx.commandHistory.GetUndoLabel().c_str());
                }
                if (!canUndo) ImGui::EndDisabled();

                if (!isSceneRoot) {
                    ImGui::SameLine();
                    if (EditorWidgets::GreenAddButton("+ Add", ImVec2(-1.0f, 0.0f))) {
                        ImGui::OpenPopup("AddComponentPopup");
                    }

                    if (ImGui::BeginPopup("AddComponentPopup")) {
                        auto addComp = [&](const char* label, ComponentFilter filter, auto emplaceFn) {
                            const std::string before = SceneSerializer::SerializeToString(scene);
                            emplaceFn();
                            m_SelectedComponent = filter;
                            if (ctx.commitSceneUndoFn) {
                                ctx.commitSceneUndoFn(std::string("Add ") + label, before);
                            }
                        };
                        if (!registry.all_of<MeshComponent>(ctx.selectedEntity) && ImGui::MenuItem("Mesh")) {
                            addComp("Mesh Component", ComponentFilter::Mesh, [&]() {
                                registry.emplace<MeshComponent>(ctx.selectedEntity);
                            });
                        }
                        if (!registry.all_of<LightComponent>(ctx.selectedEntity) && ImGui::MenuItem("Light")) {
                            addComp("Light Component", ComponentFilter::Light, [&]() {
                                registry.emplace<LightComponent>(ctx.selectedEntity);
                            });
                        }
                        if (!registry.all_of<CameraComponent>(ctx.selectedEntity) && ImGui::MenuItem("Camera")) {
                            addComp("Camera Component", ComponentFilter::Camera, [&]() {
                                registry.emplace<CameraComponent>(ctx.selectedEntity);
                            });
                        }
                        if (!registry.all_of<RotatorComponent>(ctx.selectedEntity) && ImGui::MenuItem("Rotator")) {
                            addComp("Rotator Component", ComponentFilter::Rotator, [&]() {
                                registry.emplace<RotatorComponent>(ctx.selectedEntity);
                            });
                        }
                        ImGui::EndPopup();
                    }

                    if (const auto* hier = registry.try_get<HierarchyComponent>(ctx.selectedEntity);
                        hier && hier->parent != entt::null && registry.valid(hier->parent)) {
                        const auto* pTag = registry.try_get<TagComponent>(hier->parent);
                        ImGui::TextDisabled("Parent: %s   (Children: %u)", pTag ? pTag->tag.c_str() : "Entity", hier->childrenCount);
                        ImGui::SameLine();
                        if (ImGui::SmallButton("Detach")) {
                            const std::string before = SceneSerializer::SerializeToString(scene);
                            scene.DetachFromParent(ctx.selectedEntity);
                            if (ctx.commitSceneUndoFn) {
                                ctx.commitSceneUndoFn("Detach Entity", before);
                            }
                        }
                    }

                    // Top Component Stack
                    ImGui::Spacing();
                    int rowCount = 1;
                    if (registry.all_of<TransformComponent>(ctx.selectedEntity)) ++rowCount;
                    if (registry.all_of<MeshComponent>(ctx.selectedEntity)) ++rowCount;
                    if (registry.all_of<LightComponent>(ctx.selectedEntity)) ++rowCount;
                    if (registry.all_of<CameraComponent>(ctx.selectedEntity)) ++rowCount;
                    if (registry.all_of<RotatorComponent>(ctx.selectedEntity)) ++rowCount;

                    const float stackH = std::min(148.0f, rowCount * (ImGui::GetFrameHeight() + 3.0f) + 12.0f);
                    ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.subPanelBg);
                    if (ImGui::BeginChild("ComponentStack", ImVec2(0.0f, stackH), true)) {
                        const char* entityName = (tag && !tag->tag.empty()) ? tag->tag.c_str() : "Entity";
                        char rootLabel[160]{};
                        std::snprintf(rootLabel, sizeof(rootLabel), "[Entity]  %s (All)", entityName);
                        if (ImGui::Selectable(rootLabel, m_SelectedComponent == ComponentFilter::All)) {
                            m_SelectedComponent = ComponentFilter::All;
                        }

                        auto drawCompRow = [&](const char* compLabel, ComponentFilter filter, auto removeFn, bool removable) {
                            ImGui::PushID(compLabel);
                            ImGui::Indent(8.0f);
                            const float availW = ImGui::GetContentRegionAvail().x;
                            const float selW = removable ? std::max(60.0f, availW - 28.0f) : 0.0f;
                            if (ImGui::Selectable(compLabel, m_SelectedComponent == filter, ImGuiSelectableFlags_None, ImVec2(selW, 0.0f))) {
                                m_SelectedComponent = filter;
                            }
                            if (removable) {
                                ImGui::SameLine(0.0f, 4.0f);
                                ImGui::PushStyleColor(ImGuiCol_Button, pal.dangerBg);
                                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, pal.dangerHover);
                                if (ImGui::SmallButton("X")) {
                                    const std::string before = SceneSerializer::SerializeToString(scene);
                                    removeFn();
                                    if (ctx.commitSceneUndoFn) {
                                        ctx.commitSceneUndoFn(std::string("Remove ") + compLabel, before);
                                    }
                                    if (m_SelectedComponent == filter) {
                                        m_SelectedComponent = ComponentFilter::All;
                                    }
                                }
                                ImGui::PopStyleColor(2);
                            }
                            ImGui::Unindent(8.0f);
                            ImGui::PopID();
                        };

                        if (registry.all_of<TransformComponent>(ctx.selectedEntity)) {
                            drawCompRow("Transform", ComponentFilter::Transform, []() {}, false);
                        }
                        if (registry.all_of<MeshComponent>(ctx.selectedEntity)) {
                            drawCompRow("Mesh", ComponentFilter::Mesh, [&]() {
                                registry.remove<MeshComponent>(ctx.selectedEntity);
                            }, true);
                        }
                        if (registry.all_of<LightComponent>(ctx.selectedEntity)) {
                            drawCompRow("Light", ComponentFilter::Light, [&]() {
                                registry.remove<LightComponent>(ctx.selectedEntity);
                            }, true);
                        }
                        if (registry.all_of<CameraComponent>(ctx.selectedEntity)) {
                            drawCompRow("Camera", ComponentFilter::Camera, [&]() {
                                registry.remove<CameraComponent>(ctx.selectedEntity);
                            }, true);
                        }
                        if (registry.all_of<RotatorComponent>(ctx.selectedEntity)) {
                            drawCompRow("Rotator", ComponentFilter::Rotator, [&]() {
                                registry.remove<RotatorComponent>(ctx.selectedEntity);
                            }, true);
                        }
                    }
                    ImGui::EndChild();
                    ImGui::PopStyleColor();
                }

                ImGui::Spacing();

                if (auto* sceneSettings = registry.try_get<SceneSettingsComponent>(ctx.selectedEntity)) {
                    if (EditorWidgets::BeginSection("Scene Settings", true)) {
                        if (EditorWidgets::BeginPropertyTable("SceneSettingsTable", 112.0f)) {
                            EditorWidgets::PropertyLabel("Controller");
                            std::vector<EditorWidgets::PickerOption> ctrlOpts{
                                {"DefaultSceneController", "DefaultSceneController", "Built-in Scene Controller"},
                                {"ShowcaseSceneController", "ShowcaseSceneController", "Sample Showcase Controller"},
                            };
                            if (!sceneSettings->controllerName.empty()) {
                                const bool exists = std::any_of(ctrlOpts.begin(), ctrlOpts.end(), [&](const auto& o) {
                                    return o.value == sceneSettings->controllerName;
                                });
                                if (!exists) {
                                    ctrlOpts.push_back({sceneSettings->controllerName, sceneSettings->controllerName, "Custom Controller"});
                                }
                            }
                            const std::string beforeCtrl = SceneSerializer::SerializeToString(scene);
                            if (EditorWidgets::SearchablePickerCombo("##SceneCtrlPicker", sceneSettings->controllerName, ctrlOpts, "None")) {
                                if (ctx.commitSceneUndoFn) {
                                    ctx.commitSceneUndoFn("Change Scene Controller", beforeCtrl);
                                }
                            }

                            EditorWidgets::PropertyLabel("Sky Color");
                            ImGui::ColorEdit3("##SkyClearColor", &sceneSettings->skyClearColor.x);
                            captureBaselineOnActivate();
                            commitOnDeactivate("Edit Sky Color");

                            bool gravDone = false;
                            if (ctx.activeSceneEditBaseline.empty()) {
                                // Handled via drag activation below: capture lazily when modified
                            }
                            const std::string gravBefore = SceneSerializer::SerializeToString(scene);
                            if (EditorWidgets::PropertyVec3("Gravity", &sceneSettings->gravity.x, 0.0f, 0.1f, &gravDone)) {
                                if (ctx.activeSceneEditBaseline.empty()) {
                                    ctx.activeSceneEditBaseline = gravBefore;
                                }
                            }
                            if (gravDone && !ctx.activeSceneEditBaseline.empty()) {
                                if (ctx.commitSceneUndoFn) {
                                    ctx.commitSceneUndoFn("Edit Scene Gravity", ctx.activeSceneEditBaseline);
                                }
                                ctx.activeSceneEditBaseline.clear();
                            }

                            EditorWidgets::PropertyLabel("Notes");
                            char descBuf[256]{};
                            std::snprintf(descBuf, sizeof(descBuf), "%s", sceneSettings->description.c_str());
                            if (ImGui::InputText("##SceneNotes", descBuf, sizeof(descBuf))) {
                                sceneSettings->description = descBuf;
                            }
                            captureBaselineOnActivate();
                            commitOnDeactivate("Edit Scene Notes");

                            EditorWidgets::EndPropertyTable();
                        }
                    }
                }

                if (!isSceneRoot) {
                    const bool showAll = (m_SelectedComponent == ComponentFilter::All);

                    if ((showAll || m_SelectedComponent == ComponentFilter::Transform)) {
                        if (auto* transform = registry.try_get<TransformComponent>(ctx.selectedEntity)) {
                            if (EditorWidgets::BeginSection("Transform", true)) {
                                if (EditorWidgets::BeginPropertyTable("TransformTable", 96.0f)) {
                                    auto drawTransformVec = [&](const char* label, glm::vec3& vec, float resetVal, float speed) {
                                        bool done = false;
                                        const std::string snapBefore = SceneSerializer::SerializeToString(scene);
                                        if (EditorWidgets::PropertyVec3(label, &vec.x, resetVal, speed, &done)) {
                                            if (ctx.activeSceneEditBaseline.empty()) {
                                                ctx.activeSceneEditBaseline = snapBefore;
                                            }
                                        }
                                        if (done && !ctx.activeSceneEditBaseline.empty()) {
                                            if (ctx.commitSceneUndoFn) {
                                                ctx.commitSceneUndoFn(std::string("Edit ") + label, ctx.activeSceneEditBaseline);
                                            }
                                            ctx.activeSceneEditBaseline.clear();
                                        }
                                    };

                                    drawTransformVec("Location", transform->position, 0.0f, 0.05f);
                                    drawTransformVec("Rotation", transform->rotationEuler, 0.0f, 0.5f);
                                    drawTransformVec("Scale", transform->scale, 1.0f, 0.02f);
                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }
                    }

                    if ((showAll || m_SelectedComponent == ComponentFilter::Mesh)) {
                        if (auto* mesh = registry.try_get<MeshComponent>(ctx.selectedEntity)) {
                            if (EditorWidgets::BeginSection("Mesh", true)) {
                                if (EditorWidgets::BeginPropertyTable("MeshTable", 104.0f)) {
                                    std::vector<EditorWidgets::PickerOption> meshOpts;
                                    for (const auto& asset : AssetManager::GetAllAssets()) {
                                        if (asset.type == AssetType::Mesh) {
                                            meshOpts.push_back(EditorWidgets::PickerOption{
                                                .value = asset.virtualPath,
                                                .label = asset.physicalPath.stem().string(),
                                                .subtitle = asset.virtualPath
                                            });
                                        }
                                    }

                                    EditorWidgets::PropertyLabel("Static Mesh");
                                    const entt::entity targetEntity = ctx.selectedEntity;
                                    const std::string beforeMesh = SceneSerializer::SerializeToString(scene);
                                    if (EditorWidgets::SearchablePickerCombo(
                                            "##StaticMeshPicker",
                                            mesh->assetPath,
                                            meshOpts,
                                            "Select Mesh Asset...",
                                            "+ Import",
                                            [&ctx, targetEntity]() {
                                                if (!ctx.importAssetDialogFn) return;
                                                const std::filesystem::path targetDir = ctx.contentCurrentDir.empty()
                                                    ? VFS::GetContentRoot()
                                                    : ctx.contentCurrentDir;
                                                ctx.importAssetDialogFn(targetDir, [&ctx, targetEntity](const std::filesystem::path& importedPath) {
                                                    if (!ctx.engine) return;
                                                    auto& reg = ctx.engine->GetActiveScene().GetRegistry();
                                                    if (reg.valid(targetEntity)) {
                                                        if (auto* mc = reg.try_get<MeshComponent>(targetEntity)) {
                                                            const std::string before = SceneSerializer::SerializeToString(ctx.engine->GetActiveScene());
                                                            mc->assetPath = VFS::ToVirtual(importedPath);
                                                            if (ctx.commitSceneUndoFn) {
                                                                ctx.commitSceneUndoFn("Assign Imported Mesh", before);
                                                            }
                                                        }
                                                    }
                                                });
                                            })) {
                                        if (ctx.commitSceneUndoFn) {
                                            ctx.commitSceneUndoFn("Change Static Mesh", beforeMesh);
                                        }
                                    }

                                    const char* typeNames[] = {"Static", "Dynamic", "Skeletal"};
                                    int typeIdx = static_cast<int>(mesh->type);
                                    EditorWidgets::PropertyLabel("Mesh Type");
                                    if (ImGui::Combo("##MeshType", &typeIdx, typeNames, IM_ARRAYSIZE(typeNames))) {
                                        const std::string beforeType = SceneSerializer::SerializeToString(scene);
                                        mesh->type = static_cast<MeshType>(typeIdx);
                                        if (ctx.commitSceneUndoFn) {
                                            ctx.commitSceneUndoFn("Change Mesh Type", beforeType);
                                        }
                                    }

                                    EditorWidgets::PropertyLabel("Base Color");
                                    ImGui::ColorEdit4("##BaseColor", &mesh->color.x);
                                    captureBaselineOnActivate();
                                    commitOnDeactivate("Edit Mesh Color");

                                    EditorWidgets::PropertyLabel("Visible");
                                    bool visBefore = mesh->visible;
                                    const std::string visSnap = SceneSerializer::SerializeToString(scene);
                                    if (ImGui::Checkbox("##MeshVisible", &mesh->visible) && mesh->visible != visBefore) {
                                        if (ctx.commitSceneUndoFn) {
                                            ctx.commitSceneUndoFn("Toggle Mesh Visibility", visSnap);
                                        }
                                    }

                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }
                    }

                    if ((showAll || m_SelectedComponent == ComponentFilter::Light)) {
                        if (auto* light = registry.try_get<LightComponent>(ctx.selectedEntity)) {
                            if (EditorWidgets::BeginSection("Light", true)) {
                                if (EditorWidgets::BeginPropertyTable("LightTable", 104.0f)) {
                                    EditorWidgets::PropertyLabel("Color");
                                    ImGui::ColorEdit3("##LightColor", &light->color.x);
                                    captureBaselineOnActivate();
                                    commitOnDeactivate("Edit Light Color");

                                    EditorWidgets::PropertyLabel("Intensity");
                                    ImGui::DragFloat("##LightIntensity", &light->intensity, 0.05f, 0.0f, 10.0f, "%.2f");
                                    captureBaselineOnActivate();
                                    commitOnDeactivate("Edit Light Intensity");

                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }
                    }

                    if ((showAll || m_SelectedComponent == ComponentFilter::Camera)) {
                        if (auto* cam = registry.try_get<CameraComponent>(ctx.selectedEntity)) {
                            if (EditorWidgets::BeginSection("Camera", true)) {
                                if (EditorWidgets::BeginPropertyTable("CameraTable", 104.0f)) {
                                    EditorWidgets::PropertyLabel("FOV");
                                    ImGui::SliderFloat("##CameraFOV", &cam->fovDegrees, 25.0f, 120.0f, "%.1f");
                                    captureBaselineOnActivate();
                                    commitOnDeactivate("Edit Camera FOV");

                                    EditorWidgets::PropertyLabel("Primary");
                                    const std::string camSnap = SceneSerializer::SerializeToString(scene);
                                    if (ImGui::Checkbox("##CameraPrimary", &cam->primary)) {
                                        if (ctx.commitSceneUndoFn) {
                                            ctx.commitSceneUndoFn("Toggle Primary Camera", camSnap);
                                        }
                                    }

                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }
                    }

                    if ((showAll || m_SelectedComponent == ComponentFilter::Rotator)) {
                        if (auto* rot = registry.try_get<RotatorComponent>(ctx.selectedEntity)) {
                            if (EditorWidgets::BeginSection("Rotator", true)) {
                                if (EditorWidgets::BeginPropertyTable("RotatorTable", 104.0f)) {
                                    bool rotDone = false;
                                    const std::string rotBefore = SceneSerializer::SerializeToString(scene);
                                    if (EditorWidgets::PropertyVec3("Speed (deg/s)", &rot->angularVelocityDeg.x, 0.0f, 1.0f, &rotDone)) {
                                        if (ctx.activeSceneEditBaseline.empty()) {
                                            ctx.activeSceneEditBaseline = rotBefore;
                                        }
                                    }
                                    if (rotDone && !ctx.activeSceneEditBaseline.empty()) {
                                        if (ctx.commitSceneUndoFn) {
                                            ctx.commitSceneUndoFn("Edit Rotator Speed", ctx.activeSceneEditBaseline);
                                        }
                                        ctx.activeSceneEditBaseline.clear();
                                    }

                                    EditorWidgets::PropertyLabel("Enabled");
                                    const std::string rotEnSnap = SceneSerializer::SerializeToString(scene);
                                    if (ImGui::Checkbox("##RotatorEnabled", &rot->enabled)) {
                                        if (ctx.commitSceneUndoFn) {
                                            ctx.commitSceneUndoFn("Toggle Rotator", rotEnSnap);
                                        }
                                    }

                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }
                    }
                }

                ImGui::PopID();
            } else {
                ImGui::TextDisabled("Select an entity or Scene Root in the Outliner.");
            }
        }
        ImGui::End();
    }

}
