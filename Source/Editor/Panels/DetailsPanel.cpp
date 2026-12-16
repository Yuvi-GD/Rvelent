#include "Editor/Panels/DetailsPanel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Interfaces/Assets/MeshData.h"
#include "Kernel/IO/VFS.h"
#include "Runtime/Assets/AssetManager.h"

namespace Rvelent {

    namespace {
        bool NearlyEqualVec3(const glm::vec3& a, const glm::vec3& b) {
            return std::abs(a.x - b.x) < 0.001f && std::abs(a.y - b.y) < 0.001f && std::abs(a.z - b.z) < 0.001f;
        }

        bool NearlyEqualVec4(const glm::vec4& a, const glm::vec4& b) {
            return std::abs(a.x - b.x) < 0.001f && std::abs(a.y - b.y) < 0.001f &&
                   std::abs(a.z - b.z) < 0.001f && std::abs(a.w - b.w) < 0.001f;
        }
    }

    void DetailsPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open || !ctx.engine) {
            return;
        }

        if (ImGui::Begin("Details", &m_Open)) {
            IWorldService* world = ctx.world;
            if (!world) {
                ImGui::TextDisabled("No active world framework (enable Scene_EnTT in Add-ons).");
                ImGui::End();
                return;
            }

            const auto& pal = EditorTheme::GetPalette();

            if (ctx.selectedEntity != m_LastEntity) {
                m_LastEntity = ctx.selectedEntity;
                m_SelectedComponent = ComponentFilter::All;
                ctx.activeSceneEditBaseline.clear();
            }

            auto captureBaselineOnActivate = [&]() {
                if (ImGui::IsItemActivated()) {
                    ctx.activeSceneEditBaseline = world->SerializeToString();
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

            if (ctx.selectedEntity != kNullEntity && world->IsValid(ctx.selectedEntity)) {
                const EntityId entity = ctx.selectedEntity;
                ImGui::PushID(static_cast<int>(entity & 0x7FFFFFFFULL));
                const bool isSceneRoot = world->HasComponent(entity, ComponentKind::SceneSettings);

                std::string currentTag = world->GetTag(entity);
                char buf[128]{};
                std::snprintf(buf, sizeof(buf), "%s", currentTag.c_str());
                ImGui::SetNextItemWidth(isSceneRoot ? -1.0f : -76.0f);
                if (ImGui::InputText("##EntityName", buf, sizeof(buf))) {
                    world->SetTag(entity, buf);
                }
                captureBaselineOnActivate();
                commitOnDeactivate("Rename Entity");

                if (!isSceneRoot) {
                    ImGui::SameLine();
                    if (EditorWidgets::GreenAddButton("+ Add", ImVec2(-1.0f, 0.0f))) {
                        EditorWidgets::OpenPopupBelowLastItem("AddComponentPopup");
                    }

                    if (ImGui::BeginPopup("AddComponentPopup")) {
                        auto addComp = [&](const char* label, ComponentFilter filter, ComponentKind kind) {
                            const std::string before = world->SerializeToString();
                            world->AddComponent(entity, kind);
                            m_SelectedComponent = filter;
                            if (ctx.commitSceneUndoFn) {
                                ctx.commitSceneUndoFn(std::string("Add ") + label, before);
                            }
                        };
                        std::vector<EditorWidgets::ContextMenuEntry> compMenu{
                            EditorWidgets::ContextMenuEntry::Header("COMPONENTS"),
                            EditorWidgets::ContextMenuEntry::Item("Mesh", [&]() {
                                addComp("Mesh Component", ComponentFilter::Mesh, ComponentKind::Mesh);
                            }, !world->HasComponent(entity, ComponentKind::Mesh)),
                            EditorWidgets::ContextMenuEntry::Item("Light", [&]() {
                                addComp("Light Component", ComponentFilter::Light, ComponentKind::Light);
                            }, !world->HasComponent(entity, ComponentKind::Light)),
                            EditorWidgets::ContextMenuEntry::Item("Camera", [&]() {
                                addComp("Camera Component", ComponentFilter::Camera, ComponentKind::Camera);
                            }, !world->HasComponent(entity, ComponentKind::Camera)),
                            EditorWidgets::ContextMenuEntry::Item("Rotator", [&]() {
                                addComp("Rotator Component", ComponentFilter::Rotator, ComponentKind::Rotator);
                            }, !world->HasComponent(entity, ComponentKind::Rotator)),
                            EditorWidgets::ContextMenuEntry::Item("Rigid Body", [&]() {
                                addComp("Rigid Body", ComponentFilter::RigidBody, ComponentKind::RigidBody);
                            }, !world->HasComponent(entity, ComponentKind::RigidBody)),
                            EditorWidgets::ContextMenuEntry::Item("Collider", [&]() {
                                addComp("Collider", ComponentFilter::Collider, ComponentKind::Collider);
                            }, !world->HasComponent(entity, ComponentKind::Collider)),
                        };
                        EditorWidgets::DrawGroupedMenu(compMenu);
                        ImGui::EndPopup();
                    }

                    const HierarchyData hier = world->GetHierarchy(entity);
                    if (hier.parent != kNullEntity && world->IsValid(hier.parent)) {
                        const std::string pTag = world->GetTag(hier.parent);
                        ImGui::TextDisabled("Parent: %s   (Children: %u)", pTag.c_str(), hier.childrenCount);
                        ImGui::SameLine();
                        if (ImGui::SmallButton("Detach")) {
                            const std::string before = world->SerializeToString();
                            world->DetachFromParent(entity);
                            if (ctx.commitSceneUndoFn) {
                                ctx.commitSceneUndoFn("Detach Entity", before);
                            }
                        }
                    }

                    ImGui::Spacing();
                    int rowCount = 1;
                    if (world->HasComponent(entity, ComponentKind::Transform)) ++rowCount;
                    if (world->HasComponent(entity, ComponentKind::Mesh)) ++rowCount;
                    if (world->HasComponent(entity, ComponentKind::Light)) ++rowCount;
                    if (world->HasComponent(entity, ComponentKind::Camera)) ++rowCount;
                    if (world->HasComponent(entity, ComponentKind::Rotator)) ++rowCount;
                    if (world->HasComponent(entity, ComponentKind::RigidBody)) ++rowCount;
                    if (world->HasComponent(entity, ComponentKind::Collider)) ++rowCount;

                    const float stackH = std::min(148.0f, rowCount * (ImGui::GetFrameHeight() + 3.0f) + 12.0f);
                    ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.subPanelBg);
                    if (ImGui::BeginChild("ComponentStack", ImVec2(0.0f, stackH), true)) {
                        if (ImGui::Selectable("Root", m_SelectedComponent == ComponentFilter::All)) {
                            m_SelectedComponent = ComponentFilter::All;
                        }

                        auto drawCompRow = [&](const char* compLabel, ComponentFilter filter, ComponentKind kind, bool removable) {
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
                                    const std::string before = world->SerializeToString();
                                    world->RemoveComponent(entity, kind);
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

                        if (world->HasComponent(entity, ComponentKind::Transform)) {
                            drawCompRow("Transform", ComponentFilter::Transform, ComponentKind::Transform, false);
                        }
                        if (world->HasComponent(entity, ComponentKind::Mesh)) {
                            drawCompRow("Mesh", ComponentFilter::Mesh, ComponentKind::Mesh, true);
                        }
                        if (world->HasComponent(entity, ComponentKind::Light)) {
                            drawCompRow("Light", ComponentFilter::Light, ComponentKind::Light, true);
                        }
                        if (world->HasComponent(entity, ComponentKind::Camera)) {
                            drawCompRow("Camera", ComponentFilter::Camera, ComponentKind::Camera, true);
                        }
                        if (world->HasComponent(entity, ComponentKind::Rotator)) {
                            drawCompRow("Rotator", ComponentFilter::Rotator, ComponentKind::Rotator, true);
                        }
                        if (world->HasComponent(entity, ComponentKind::RigidBody)) {
                            drawCompRow("Rigid Body", ComponentFilter::RigidBody, ComponentKind::RigidBody, true);
                        }
                        if (world->HasComponent(entity, ComponentKind::Collider)) {
                            drawCompRow("Collider", ComponentFilter::Collider, ComponentKind::Collider, true);
                        }
                    }
                    ImGui::EndChild();
                    ImGui::PopStyleColor();
                }

                ImGui::Spacing();

                SceneSettingsData sceneSettings{};
                if (world->GetSceneSettings(entity, sceneSettings)) {
                    const SceneSettingsData defaults{};
                    if (EditorWidgets::BeginSection("Scene Settings", true)) {
                        if (EditorWidgets::BeginPropertyTable("SceneSettingsTable", 112.0f)) {
                            EditorWidgets::PropertyLabel("Controller");
                            std::vector<EditorWidgets::PickerOption> ctrlOpts{
                                {"DefaultSceneController", "DefaultSceneController", "Built-in Scene Controller"},
                                {"ShowcaseSceneController", "ShowcaseSceneController", "Sample Scene Controller"},
                            };
                            if (!sceneSettings.controllerName.empty() &&
                                std::none_of(ctrlOpts.begin(), ctrlOpts.end(), [&](const auto& o) { return o.value == sceneSettings.controllerName; })) {
                                ctrlOpts.push_back({sceneSettings.controllerName, sceneSettings.controllerName, "Custom Controller"});
                            }
                            const bool ctrlMod = (sceneSettings.controllerName != defaults.controllerName);
                            if (ctrlMod) ImGui::SetNextItemWidth(-46.0f);
                            const std::string beforeCtrl = world->SerializeToString();
                            if (EditorWidgets::SearchablePickerCombo("##SceneCtrlPicker", sceneSettings.controllerName, ctrlOpts, "None")) {
                                world->SetSceneSettings(entity, sceneSettings);
                                if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Change Scene Controller", beforeCtrl);
                            }
                            if (EditorWidgets::ResetPropertyButton("RstCtrl", ctrlMod)) {
                                const std::string b = world->SerializeToString();
                                sceneSettings.controllerName = defaults.controllerName;
                                world->SetSceneSettings(entity, sceneSettings);
                                if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Controller", b);
                            }

                            EditorWidgets::PropertyLabel("Sky Color");
                            const bool skyMod = !NearlyEqualVec3(sceneSettings.skyClearColor, defaults.skyClearColor);
                            if (skyMod) ImGui::SetNextItemWidth(-46.0f);
                            if (ImGui::ColorEdit3("##SkyClearColor", &sceneSettings.skyClearColor.x)) {
                                world->SetSceneSettings(entity, sceneSettings);
                            }
                            captureBaselineOnActivate();
                            commitOnDeactivate("Edit Sky Color");
                            if (EditorWidgets::ResetPropertyButton("ResetSky", skyMod)) {
                                const std::string before = world->SerializeToString();
                                sceneSettings.skyClearColor = defaults.skyClearColor;
                                world->SetSceneSettings(entity, sceneSettings);
                                if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Sky Color", before);
                            }

                            bool gravDone = false;
                            const std::string gravBefore = world->SerializeToString();
                            if (EditorWidgets::PropertyVec3("Gravity", &sceneSettings.gravity.x, 0.0f, 0.1f, &gravDone)) {
                                if (ctx.activeSceneEditBaseline.empty()) {
                                    ctx.activeSceneEditBaseline = gravBefore;
                                }
                                world->SetSceneSettings(entity, sceneSettings);
                            }
                            if (gravDone && !ctx.activeSceneEditBaseline.empty()) {
                                if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Edit Scene Gravity", ctx.activeSceneEditBaseline);
                                ctx.activeSceneEditBaseline.clear();
                            }
                            if (EditorWidgets::ResetPropertyButton("RstGrav", !NearlyEqualVec3(sceneSettings.gravity, defaults.gravity))) {
                                const std::string b = world->SerializeToString();
                                sceneSettings.gravity = defaults.gravity;
                                world->SetSceneSettings(entity, sceneSettings);
                                if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Gravity", b);
                            }

                            EditorWidgets::PropertyLabel("Notes");
                            const bool notesMod = !sceneSettings.description.empty();
                            if (notesMod) ImGui::SetNextItemWidth(-46.0f);
                            char descBuf[256]{};
                            std::snprintf(descBuf, sizeof(descBuf), "%s", sceneSettings.description.c_str());
                            if (ImGui::InputText("##SceneNotes", descBuf, sizeof(descBuf))) {
                                sceneSettings.description = descBuf;
                                world->SetSceneSettings(entity, sceneSettings);
                            }
                            captureBaselineOnActivate();
                            commitOnDeactivate("Edit Scene Notes");
                            if (EditorWidgets::ResetPropertyButton("RstNotes", notesMod)) {
                                const std::string b = world->SerializeToString();
                                sceneSettings.description.clear();
                                world->SetSceneSettings(entity, sceneSettings);
                                if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Clear Scene Notes", b);
                            }

                            EditorWidgets::EndPropertyTable();
                        }
                    }
                }

                if (!isSceneRoot) {
                    const bool showAll = (m_SelectedComponent == ComponentFilter::All);

                    TransformData transform{};
                    if ((showAll || m_SelectedComponent == ComponentFilter::Transform) && world->GetTransform(entity, transform)) {
                        const TransformData defaults{};
                        if (EditorWidgets::BeginSection("Transform", true)) {
                            if (EditorWidgets::BeginPropertyTable("TransformTable", 96.0f)) {
                                auto drawTransformVec = [&](const char* label, const char* rstId, glm::vec3& vec, const glm::vec3& defVec, float resetVal, float speed) {
                                    bool done = false;
                                    const std::string snapBefore = world->SerializeToString();
                                    if (EditorWidgets::PropertyVec3(label, &vec.x, resetVal, speed, &done)) {
                                        if (ctx.activeSceneEditBaseline.empty()) {
                                            ctx.activeSceneEditBaseline = snapBefore;
                                        }
                                        world->SetTransform(entity, transform);
                                    }
                                    if (done && !ctx.activeSceneEditBaseline.empty()) {
                                        if (ctx.commitSceneUndoFn) {
                                            ctx.commitSceneUndoFn(std::string("Edit ") + label, ctx.activeSceneEditBaseline);
                                        }
                                        ctx.activeSceneEditBaseline.clear();
                                    }
                                    if (EditorWidgets::ResetPropertyButton(rstId, !NearlyEqualVec3(vec, defVec))) {
                                        const std::string b = world->SerializeToString();
                                        vec = defVec;
                                        world->SetTransform(entity, transform);
                                        if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn(std::string("Reset ") + label, b);
                                    }
                                };

                                drawTransformVec("Location", "RstLoc", transform.position, defaults.position, 0.0f, 0.05f);
                                drawTransformVec("Rotation", "RstRot", transform.rotationEuler, defaults.rotationEuler, 0.0f, 0.5f);
                                drawTransformVec("Scale", "RstScale", transform.scale, defaults.scale, 1.0f, 0.02f);
                                EditorWidgets::EndPropertyTable();
                            }
                        }
                    }

                    MeshComponentData mesh{};
                    if ((showAll || m_SelectedComponent == ComponentFilter::Mesh) && world->GetMesh(entity, mesh)) {
                        const MeshComponentData defaults{};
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
                                const bool meshMod = (mesh.assetPath != defaults.assetPath);
                                if (meshMod) ImGui::SetNextItemWidth(-46.0f);
                                const std::string beforeMesh = world->SerializeToString();
                                if (EditorWidgets::SearchablePickerCombo(
                                        "##StaticMeshPicker",
                                        mesh.assetPath,
                                        meshOpts,
                                        "Select Mesh Asset...",
                                        "+ Import",
                                        [&ctx, entity]() {
                                            if (!ctx.importAssetDialogFn) return;
                                            const std::filesystem::path targetDir = ctx.contentCurrentDir.empty()
                                                ? VFS::GetContentRoot()
                                                : ctx.contentCurrentDir;
                                            ctx.importAssetDialogFn(targetDir, [&ctx, entity](const std::filesystem::path& importedPath) {
                                                if (!ctx.world || !ctx.world->IsValid(entity)) return;
                                                MeshComponentData mc;
                                                if (ctx.world->GetMesh(entity, mc)) {
                                                    const std::string before = ctx.world->SerializeToString();
                                                    mc.assetPath = VFS::ToVirtual(importedPath);
                                                    ctx.world->SetMesh(entity, mc);
                                                    if (ctx.commitSceneUndoFn) {
                                                        ctx.commitSceneUndoFn("Assign Imported Mesh", before);
                                                    }
                                                }
                                            });
                                        })) {
                                    world->SetMesh(entity, mesh);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Change Static Mesh", beforeMesh);
                                }
                                if (EditorWidgets::ResetPropertyButton("RstMeshAsset", meshMod)) {
                                    const std::string b = world->SerializeToString();
                                    mesh.assetPath = defaults.assetPath;
                                    world->SetMesh(entity, mesh);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Static Mesh", b);
                                }

                                const char* typeNames[] = {"Static", "Dynamic", "Skeletal"};
                                int typeIdx = static_cast<int>(mesh.type);
                                const bool typeMod = (mesh.type != defaults.type);
                                EditorWidgets::PropertyLabel("Mesh Type");
                                if (typeMod) ImGui::SetNextItemWidth(-46.0f);
                                if (ImGui::Combo("##MeshType", &typeIdx, typeNames, IM_ARRAYSIZE(typeNames))) {
                                    const std::string beforeType = world->SerializeToString();
                                    mesh.type = static_cast<MeshType>(typeIdx);
                                    world->SetMesh(entity, mesh);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Change Mesh Type", beforeType);
                                }
                                if (EditorWidgets::ResetPropertyButton("RstMeshType", typeMod)) {
                                    const std::string b = world->SerializeToString();
                                    mesh.type = defaults.type;
                                    world->SetMesh(entity, mesh);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Mesh Type", b);
                                }

                                EditorWidgets::PropertyLabel("Base Color");
                                const bool colMod = !NearlyEqualVec4(mesh.color, defaults.color);
                                if (colMod) ImGui::SetNextItemWidth(-46.0f);
                                if (ImGui::ColorEdit4("##BaseColor", &mesh.color.x)) {
                                    world->SetMesh(entity, mesh);
                                }
                                captureBaselineOnActivate();
                                commitOnDeactivate("Edit Mesh Color");
                                if (EditorWidgets::ResetPropertyButton("ResetMeshCol", colMod)) {
                                    const std::string before = world->SerializeToString();
                                    mesh.color = defaults.color;
                                    world->SetMesh(entity, mesh);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Base Color", before);
                                }

                                EditorWidgets::PropertyLabel("Metallic");
                                const bool metallicMod = std::abs(mesh.metallic - defaults.metallic) > 0.001f;
                                if (metallicMod) ImGui::SetNextItemWidth(-46.0f);
                                if (ImGui::SliderFloat("##MeshMetallic", &mesh.metallic, 0.0f, 1.0f, "%.2f")) {
                                    world->SetMesh(entity, mesh);
                                }
                                captureBaselineOnActivate();
                                commitOnDeactivate("Edit Mesh Metallic");
                                if (EditorWidgets::ResetPropertyButton("ResetMeshMetal", metallicMod)) {
                                    const std::string before = world->SerializeToString();
                                    mesh.metallic = defaults.metallic;
                                    world->SetMesh(entity, mesh);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Metallic", before);
                                }

                                EditorWidgets::PropertyLabel("Roughness");
                                const bool roughnessMod = std::abs(mesh.roughness - defaults.roughness) > 0.001f;
                                if (roughnessMod) ImGui::SetNextItemWidth(-46.0f);
                                if (ImGui::SliderFloat("##MeshRoughness", &mesh.roughness, 0.04f, 1.0f, "%.2f")) {
                                    world->SetMesh(entity, mesh);
                                }
                                captureBaselineOnActivate();
                                commitOnDeactivate("Edit Mesh Roughness");
                                if (EditorWidgets::ResetPropertyButton("ResetMeshRough", roughnessMod)) {
                                    const std::string before = world->SerializeToString();
                                    mesh.roughness = defaults.roughness;
                                    world->SetMesh(entity, mesh);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Roughness", before);
                                }

                                EditorWidgets::PropertyLabel("Visible");
                                const bool visMod = (mesh.visible != defaults.visible);
                                const std::string visSnap = world->SerializeToString();
                                if (ImGui::Checkbox("##MeshVisible", &mesh.visible)) {
                                    world->SetMesh(entity, mesh);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Toggle Mesh Visibility", visSnap);
                                }
                                if (EditorWidgets::ResetPropertyButton("ResetMeshVis", visMod)) {
                                    const std::string before = world->SerializeToString();
                                    mesh.visible = defaults.visible;
                                    world->SetMesh(entity, mesh);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Mesh Visibility", before);
                                }

                                EditorWidgets::EndPropertyTable();
                            }
                        }
                    }

                    LightComponentData light{};
                    if ((showAll || m_SelectedComponent == ComponentFilter::Light) && world->GetLight(entity, light)) {
                        const LightComponentData defaults{};
                        if (EditorWidgets::BeginSection("Light", true)) {
                            if (EditorWidgets::BeginPropertyTable("LightTable", 104.0f)) {
                                EditorWidgets::PropertyLabel("Color");
                                const bool ltColMod = !NearlyEqualVec3(light.color, defaults.color);
                                if (ltColMod) ImGui::SetNextItemWidth(-46.0f);
                                if (ImGui::ColorEdit3("##LightColor", &light.color.x)) {
                                    world->SetLight(entity, light);
                                }
                                captureBaselineOnActivate();
                                commitOnDeactivate("Edit Light Color");
                                if (EditorWidgets::ResetPropertyButton("ResetLtCol", ltColMod)) {
                                    const std::string before = world->SerializeToString();
                                    light.color = defaults.color;
                                    world->SetLight(entity, light);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Light Color", before);
                                }

                                EditorWidgets::PropertyLabel("Intensity");
                                const bool intMod = std::abs(light.intensity - defaults.intensity) > 0.001f;
                                if (intMod) ImGui::SetNextItemWidth(-46.0f);
                                if (ImGui::DragFloat("##LightIntensity", &light.intensity, 0.05f, 0.0f, 10.0f, "%.2f")) {
                                    world->SetLight(entity, light);
                                }
                                captureBaselineOnActivate();
                                commitOnDeactivate("Edit Light Intensity");
                                if (EditorWidgets::ResetPropertyButton("ResetLtInt", intMod)) {
                                    const std::string before = world->SerializeToString();
                                    light.intensity = defaults.intensity;
                                    world->SetLight(entity, light);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Light Intensity", before);
                                }

                                if (light.type == LightComponentData::Type::Point ||
                                    light.type == LightComponentData::Type::Spot) {
                                    EditorWidgets::PropertyLabel("Range");
                                    const bool rangeMod = std::abs(light.range - defaults.range) > 0.001f;
                                    if (rangeMod) ImGui::SetNextItemWidth(-46.0f);
                                    if (ImGui::DragFloat("##LightRange", &light.range, 0.1f, 0.5f, 200.0f, "%.2f")) {
                                        world->SetLight(entity, light);
                                    }
                                    captureBaselineOnActivate();
                                    commitOnDeactivate("Edit Light Range");
                                    if (EditorWidgets::ResetPropertyButton("ResetLtRange", rangeMod)) {
                                        const std::string before = world->SerializeToString();
                                        light.range = defaults.range;
                                        world->SetLight(entity, light);
                                        if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Light Range", before);
                                    }
                                }

                                EditorWidgets::EndPropertyTable();
                            }
                        }
                    }

                    CameraComponentData cam{};
                    if ((showAll || m_SelectedComponent == ComponentFilter::Camera) && world->GetCamera(entity, cam)) {
                        const CameraComponentData defaults{};
                        if (EditorWidgets::BeginSection("Camera", true)) {
                            if (EditorWidgets::BeginPropertyTable("CameraTable", 104.0f)) {
                                EditorWidgets::PropertyLabel("FOV");
                                const bool fovMod = std::abs(cam.fovDegrees - defaults.fovDegrees) > 0.01f;
                                if (fovMod) ImGui::SetNextItemWidth(-46.0f);
                                if (ImGui::SliderFloat("##CameraFOV", &cam.fovDegrees, 25.0f, 120.0f, "%.1f")) {
                                    world->SetCamera(entity, cam);
                                }
                                captureBaselineOnActivate();
                                commitOnDeactivate("Edit Camera FOV");
                                if (EditorWidgets::ResetPropertyButton("ResetCamFOV", fovMod)) {
                                    const std::string before = world->SerializeToString();
                                    cam.fovDegrees = defaults.fovDegrees;
                                    world->SetCamera(entity, cam);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Camera FOV", before);
                                }

                                EditorWidgets::PropertyLabel("Primary");
                                const bool priMod = (cam.primary != defaults.primary);
                                const std::string camSnap = world->SerializeToString();
                                if (ImGui::Checkbox("##CameraPrimary", &cam.primary)) {
                                    world->SetCamera(entity, cam);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Toggle Primary Camera", camSnap);
                                }
                                if (EditorWidgets::ResetPropertyButton("ResetCamPri", priMod)) {
                                    const std::string before = world->SerializeToString();
                                    cam.primary = defaults.primary;
                                    world->SetCamera(entity, cam);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Primary Camera", before);
                                }

                                EditorWidgets::EndPropertyTable();
                            }
                        }
                    }

                    RotatorComponentData rot{};
                    if ((showAll || m_SelectedComponent == ComponentFilter::Rotator) && world->GetRotator(entity, rot)) {
                        const RotatorComponentData defaults{};
                        if (EditorWidgets::BeginSection("Rotator", true)) {
                            if (EditorWidgets::BeginPropertyTable("RotatorTable", 104.0f)) {
                                bool rotDone = false;
                                const std::string rotBefore = world->SerializeToString();
                                if (EditorWidgets::PropertyVec3("Speed (deg/s)", &rot.angularVelocityDeg.x, 0.0f, 1.0f, &rotDone)) {
                                    if (ctx.activeSceneEditBaseline.empty()) {
                                        ctx.activeSceneEditBaseline = rotBefore;
                                    }
                                    world->SetRotator(entity, rot);
                                }
                                if (rotDone && !ctx.activeSceneEditBaseline.empty()) {
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Edit Rotator Speed", ctx.activeSceneEditBaseline);
                                    ctx.activeSceneEditBaseline.clear();
                                }
                                if (EditorWidgets::ResetPropertyButton("RstRotSpd", !NearlyEqualVec3(rot.angularVelocityDeg, defaults.angularVelocityDeg))) {
                                    const std::string b = world->SerializeToString();
                                    rot.angularVelocityDeg = defaults.angularVelocityDeg;
                                    world->SetRotator(entity, rot);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Rotator Speed", b);
                                }

                                EditorWidgets::PropertyLabel("Enabled");
                                const bool enMod = (rot.enabled != defaults.enabled);
                                const std::string rotEnSnap = world->SerializeToString();
                                if (ImGui::Checkbox("##RotatorEnabled", &rot.enabled)) {
                                    world->SetRotator(entity, rot);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Toggle Rotator", rotEnSnap);
                                }
                                if (EditorWidgets::ResetPropertyButton("ResetRotEn", enMod)) {
                                    const std::string before = world->SerializeToString();
                                    rot.enabled = defaults.enabled;
                                    world->SetRotator(entity, rot);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Rotator Enabled", before);
                                }

                                EditorWidgets::EndPropertyTable();
                            }
                        }
                    }

                    RigidBodyComponentData rigid{};
                    if ((showAll || m_SelectedComponent == ComponentFilter::RigidBody) && world->GetRigidBody(entity, rigid)) {
                        const RigidBodyComponentData defaults{};
                        if (EditorWidgets::BeginSection("Rigid Body", true)) {
                            if (EditorWidgets::BeginPropertyTable("RigidBodyTable", 104.0f)) {
                                const char* motionNames[] = {"Static", "Kinematic", "Dynamic"};
                                int motion = std::clamp(static_cast<int>(rigid.motionType), 0, 2);
                                EditorWidgets::PropertyLabel("Motion Type");
                                if (ImGui::Combo("##RigidMotion", &motion, motionNames, 3)) {
                                    const std::string before = world->SerializeToString();
                                    rigid.motionType = static_cast<uint8_t>(motion);
                                    world->SetRigidBody(entity, rigid);
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Change Rigid Body Motion", before);
                                }
                                if (EditorWidgets::ResetPropertyButton("RstRigidMotion", rigid.motionType != defaults.motionType)) {
                                    const std::string before = world->SerializeToString(); rigid.motionType = defaults.motionType;
                                    world->SetRigidBody(entity, rigid); if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Rigid Body Motion", before);
                                }

                                auto dragFloat = [&](const char* label, const char* id, float& value, float def, float min, float max) {
                                    EditorWidgets::PropertyLabel(label);
                                    const bool mod = std::abs(value - def) > 0.001f;
                                    if (mod) ImGui::SetNextItemWidth(-46.0f);
                                    if (ImGui::DragFloat(id, &value, 0.01f, min, max, "%.3f")) world->SetRigidBody(entity, rigid);
                                    captureBaselineOnActivate(); commitOnDeactivate((std::string("Edit ") + label).c_str());
                                    if (EditorWidgets::ResetPropertyButton((std::string("Rst_") + id).c_str(), mod)) {
                                        const std::string before = world->SerializeToString(); value = def;
                                        world->SetRigidBody(entity, rigid); if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn((std::string("Reset ") + label), before);
                                    }
                                };
                                dragFloat("Mass", "##RigidMass", rigid.mass, defaults.mass, 0.001f, 1000.0f);
                                dragFloat("Friction", "##RigidFriction", rigid.friction, defaults.friction, 0.0f, 2.0f);
                                dragFloat("Restitution", "##RigidRestitution", rigid.restitution, defaults.restitution, 0.0f, 1.0f);
                                dragFloat("Linear Damping", "##RigidLinearDamping", rigid.linearDamping, defaults.linearDamping, 0.0f, 10.0f);
                                dragFloat("Angular Damping", "##RigidAngularDamping", rigid.angularDamping, defaults.angularDamping, 0.0f, 10.0f);

                                bool comDone = false;
                                const std::string comBefore = world->SerializeToString();
                                if (EditorWidgets::PropertyVec3("Center of Mass", &rigid.centerOfMassOffset.x, 0.0f, 0.05f, &comDone)) {
                                    if (ctx.activeSceneEditBaseline.empty()) ctx.activeSceneEditBaseline = comBefore;
                                    world->SetRigidBody(entity, rigid);
                                }
                                if (comDone && !ctx.activeSceneEditBaseline.empty()) {
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Edit Rigid Body CoM", ctx.activeSceneEditBaseline);
                                    ctx.activeSceneEditBaseline.clear();
                                }
                                if (EditorWidgets::ResetPropertyButton("RstRigidCoM", !NearlyEqualVec3(rigid.centerOfMassOffset, defaults.centerOfMassOffset))) {
                                    const std::string before = world->SerializeToString(); rigid.centerOfMassOffset = defaults.centerOfMassOffset;
                                    world->SetRigidBody(entity, rigid); if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Rigid Body CoM", before);
                                }
                                EditorWidgets::EndPropertyTable();
                            }
                        }
                    }

                    ColliderComponentData collider{};
                    if ((showAll || m_SelectedComponent == ComponentFilter::Collider) && world->GetCollider(entity, collider)) {
                        const ColliderComponentData defaults{};
                        if (EditorWidgets::BeginSection("Collider", true)) {
                            if (EditorWidgets::BeginPropertyTable("ColliderTable", 104.0f)) {
                                const char* shapeNames[] = {"Box", "Sphere", "Capsule"};
                                int shape = std::clamp(static_cast<int>(collider.shapeType), 0, 2);
                                EditorWidgets::PropertyLabel("Shape Type");
                                if (ImGui::Combo("##ColliderShape", &shape, shapeNames, 3)) {
                                    const std::string before = world->SerializeToString(); collider.shapeType = static_cast<uint8_t>(shape);
                                    world->SetCollider(entity, collider); if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Change Collider Shape", before);
                                }
                                if (EditorWidgets::ResetPropertyButton("RstColliderShape", collider.shapeType != defaults.shapeType)) {
                                    const std::string before = world->SerializeToString(); collider.shapeType = defaults.shapeType;
                                    world->SetCollider(entity, collider); if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Collider Shape", before);
                                }

                                bool extDone = false;
                                const std::string extBefore = world->SerializeToString();
                                if (EditorWidgets::PropertyVec3("Half Extents", &collider.halfExtents.x, 0.5f, 0.05f, &extDone)) {
                                    if (ctx.activeSceneEditBaseline.empty()) ctx.activeSceneEditBaseline = extBefore;
                                    world->SetCollider(entity, collider);
                                }
                                if (extDone && !ctx.activeSceneEditBaseline.empty()) {
                                    if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Edit Collider Half Extents", ctx.activeSceneEditBaseline); ctx.activeSceneEditBaseline.clear();
                                }
                                if (EditorWidgets::ResetPropertyButton("RstColliderExtents", !NearlyEqualVec3(collider.halfExtents, defaults.halfExtents))) {
                                    const std::string before = world->SerializeToString(); collider.halfExtents = defaults.halfExtents;
                                    world->SetCollider(entity, collider); if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Collider Half Extents", before);
                                }

                                EditorWidgets::PropertyLabel("Radius");
                                if (ImGui::DragFloat("##ColliderRadius", &collider.radius, 0.01f, 0.001f, 100.0f)) world->SetCollider(entity, collider);
                                captureBaselineOnActivate(); commitOnDeactivate("Edit Collider Radius");
                                if (EditorWidgets::ResetPropertyButton("RstColliderRadius", std::abs(collider.radius-defaults.radius)>0.001f)) {
                                    const std::string before = world->SerializeToString(); collider.radius = defaults.radius;
                                    world->SetCollider(entity, collider); if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Collider Radius", before);
                                }

                                EditorWidgets::PropertyLabel("Half Height");
                                if (ImGui::DragFloat("##ColliderHalfHeight", &collider.halfHeight, 0.01f, 0.001f, 100.0f)) world->SetCollider(entity, collider);
                                captureBaselineOnActivate(); commitOnDeactivate("Edit Collider Half Height");
                                if (EditorWidgets::ResetPropertyButton("RstColliderHeight", std::abs(collider.halfHeight-defaults.halfHeight)>0.001f)) {
                                    const std::string before = world->SerializeToString(); collider.halfHeight = defaults.halfHeight;
                                    world->SetCollider(entity, collider); if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Collider Half Height", before);
                                }

                                EditorWidgets::PropertyLabel("Is Sensor");
                                const std::string sensorBefore = world->SerializeToString();
                                if (ImGui::Checkbox("##ColliderSensor", &collider.isSensor)) {
                                    world->SetCollider(entity, collider); if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Toggle Collider Sensor", sensorBefore);
                                }
                                if (EditorWidgets::ResetPropertyButton("RstColliderSensor", collider.isSensor != defaults.isSensor)) {
                                    const std::string before = world->SerializeToString(); collider.isSensor = defaults.isSensor;
                                    world->SetCollider(entity, collider); if (ctx.commitSceneUndoFn) ctx.commitSceneUndoFn("Reset Collider Sensor", before);
                                }
                                EditorWidgets::EndPropertyTable();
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
