#include "Editor/Panels/DetailsPanel.h"

#include <algorithm>
#include <cstdio>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorWidgets.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Assets/Mesh.h"
#include "Runtime/Engine/Core/RvelentEngine.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"

namespace Rvelent {

    void DetailsPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open || !ctx.engine) {
            return;
        }

        if (ImGui::Begin("Details", &m_Open)) {
            auto& scene = ctx.engine->GetActiveScene();
            auto& registry = scene.GetRegistry();

            if (ctx.selectedEntity != m_LastEntity) {
                m_LastEntity = ctx.selectedEntity;
                m_SelectedComponent = ComponentFilter::All;
            }

            if (ctx.selectedEntity != entt::null && registry.valid(ctx.selectedEntity)) {
                ImGui::PushID(static_cast<int>(entt::to_integral(ctx.selectedEntity)));
                const bool isSceneRoot = registry.all_of<SceneSettingsComponent>(ctx.selectedEntity);

                auto* tag = registry.try_get<TagComponent>(ctx.selectedEntity);
                if (tag) {
                    char buf[128]{};
                    std::snprintf(buf, sizeof(buf), "%s", tag->tag.c_str());
                    ImGui::SetNextItemWidth(isSceneRoot ? -1.0f : -76.0f);
                    if (ImGui::InputText("##EntityName", buf, sizeof(buf))) {
                        tag->tag = buf;
                    }
                }

                if (!isSceneRoot) {
                    ImGui::SameLine();
                    if (EditorWidgets::GreenAddButton("+ Add", ImVec2(-1.0f, 0.0f))) {
                        ImGui::OpenPopup("AddComponentPopup");
                    }

                    if (ImGui::BeginPopup("AddComponentPopup")) {
                        if (!registry.all_of<MeshComponent>(ctx.selectedEntity) && ImGui::MenuItem("Mesh")) {
                            registry.emplace<MeshComponent>(ctx.selectedEntity);
                            m_SelectedComponent = ComponentFilter::Mesh;
                        }
                        if (!registry.all_of<LightComponent>(ctx.selectedEntity) && ImGui::MenuItem("Light")) {
                            registry.emplace<LightComponent>(ctx.selectedEntity);
                            m_SelectedComponent = ComponentFilter::Light;
                        }
                        if (!registry.all_of<CameraComponent>(ctx.selectedEntity) && ImGui::MenuItem("Camera")) {
                            registry.emplace<CameraComponent>(ctx.selectedEntity);
                            m_SelectedComponent = ComponentFilter::Camera;
                        }
                        if (!registry.all_of<RotatorComponent>(ctx.selectedEntity) && ImGui::MenuItem("Rotator")) {
                            registry.emplace<RotatorComponent>(ctx.selectedEntity);
                            m_SelectedComponent = ComponentFilter::Rotator;
                        }
                        ImGui::EndPopup();
                    }

                    if (const auto* hier = registry.try_get<HierarchyComponent>(ctx.selectedEntity);
                        hier && hier->parent != entt::null && registry.valid(hier->parent)) {
                        const auto* pTag = registry.try_get<TagComponent>(hier->parent);
                        ImGui::TextDisabled("Parent: %s   (Children: %u)", pTag ? pTag->tag.c_str() : "Entity", hier->childrenCount);
                        ImGui::SameLine();
                        if (ImGui::SmallButton("Detach")) {
                            scene.DetachFromParent(ctx.selectedEntity);
                        }
                    }

                    // Component hierarchy box at top (Root shows all; selecting a component filters Details below; removable via X)
                    ImGui::Spacing();
                    int rowCount = 1;
                    if (registry.all_of<TransformComponent>(ctx.selectedEntity)) ++rowCount;
                    if (registry.all_of<MeshComponent>(ctx.selectedEntity)) ++rowCount;
                    if (registry.all_of<LightComponent>(ctx.selectedEntity)) ++rowCount;
                    if (registry.all_of<CameraComponent>(ctx.selectedEntity)) ++rowCount;
                    if (registry.all_of<RotatorComponent>(ctx.selectedEntity)) ++rowCount;

                    const float stackH = std::min(148.0f, rowCount * (ImGui::GetFrameHeight() + 3.0f) + 12.0f);
                    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.085f, 0.092f, 0.108f, 1.0f));
                    if (ImGui::BeginChild("ComponentStack", ImVec2(0.0f, stackH), true)) {
                        const char* entityName = (tag && !tag->tag.empty()) ? tag->tag.c_str() : "Entity";
                        char rootLabel[160]{};
                        std::snprintf(rootLabel, sizeof(rootLabel), "[Entity] %s (All)", entityName);
                        if (ImGui::Selectable(rootLabel, m_SelectedComponent == ComponentFilter::All)) {
                            m_SelectedComponent = ComponentFilter::All;
                        }

                        auto drawCompRow = [&](const char* compLabel, ComponentFilter filter, auto removeFn, bool removable) {
                            ImGui::PushID(compLabel);
                            ImGui::Indent(14.0f);
                            const float availW = ImGui::GetContentRegionAvail().x;
                            const float selW = removable ? std::max(60.0f, availW - 28.0f) : 0.0f;
                            if (ImGui::Selectable(compLabel, m_SelectedComponent == filter, ImGuiSelectableFlags_None, ImVec2(selW, 0.0f))) {
                                m_SelectedComponent = filter;
                            }
                            if (removable) {
                                ImGui::SameLine(0.0f, 4.0f);
                                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.28f, 0.14f, 0.14f, 0.70f));
                                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.55f, 0.20f, 0.20f, 1.0f));
                                if (ImGui::SmallButton("X")) {
                                    removeFn();
                                    if (m_SelectedComponent == filter) {
                                        m_SelectedComponent = ComponentFilter::All;
                                    }
                                }
                                ImGui::PopStyleColor(2);
                            }
                            ImGui::Unindent(14.0f);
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
                    if (ImGui::CollapsingHeader("Scene Settings", ImGuiTreeNodeFlags_DefaultOpen)) {
                        if (EditorWidgets::BeginPropertyTable("SceneSettingsTable", 112.0f)) {
                            EditorWidgets::PropertyLabel("Controller");
                            char ctrlBuf[128]{};
                            std::snprintf(ctrlBuf, sizeof(ctrlBuf), "%s", sceneSettings->controllerName.c_str());
                            if (ImGui::InputText("##SceneCtrl", ctrlBuf, sizeof(ctrlBuf))) {
                                sceneSettings->controllerName = ctrlBuf;
                            }

                            EditorWidgets::PropertyLabel("Sky Color");
                            ImGui::ColorEdit3("##SkyClearColor", &sceneSettings->skyClearColor.x);

                            EditorWidgets::PropertyVec3("Gravity", &sceneSettings->gravity.x, 0.0f, 0.1f);

                            EditorWidgets::PropertyLabel("Notes");
                            char descBuf[256]{};
                            std::snprintf(descBuf, sizeof(descBuf), "%s", sceneSettings->description.c_str());
                            if (ImGui::InputText("##SceneNotes", descBuf, sizeof(descBuf))) {
                                sceneSettings->description = descBuf;
                            }

                            EditorWidgets::EndPropertyTable();
                        }
                    }
                }

                if (!isSceneRoot) {
                    const bool showAll = (m_SelectedComponent == ComponentFilter::All);

                    if ((showAll || m_SelectedComponent == ComponentFilter::Transform)) {
                        if (auto* transform = registry.try_get<TransformComponent>(ctx.selectedEntity)) {
                            if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
                                if (EditorWidgets::BeginPropertyTable("TransformTable", 96.0f)) {
                                    EditorWidgets::PropertyVec3("Location", &transform->position.x, 0.0f, 0.05f);
                                    EditorWidgets::PropertyVec3("Rotation", &transform->rotationEuler.x, 0.0f, 0.5f);
                                    EditorWidgets::PropertyVec3("Scale", &transform->scale.x, 1.0f, 0.02f);
                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }
                    }

                    if ((showAll || m_SelectedComponent == ComponentFilter::Mesh)) {
                        if (auto* mesh = registry.try_get<MeshComponent>(ctx.selectedEntity)) {
                            if (ImGui::CollapsingHeader("Mesh", ImGuiTreeNodeFlags_DefaultOpen)) {
                                if (EditorWidgets::BeginPropertyTable("MeshTable", 104.0f)) {
                                    const char* presetNames[] = {"Cube", "Sphere", "Torus", "Cone", "Plane"};
                                    int presetIdx = static_cast<int>(mesh->preset);
                                    EditorWidgets::PropertyLabel("Preset");
                                    if (ImGui::Combo("##Preset", &presetIdx, presetNames, IM_ARRAYSIZE(presetNames))) {
                                        mesh->preset = static_cast<MeshPreset>(presetIdx);
                                    }

                                    const char* typeNames[] = {"Static", "Dynamic", "Skeletal"};
                                    int typeIdx = static_cast<int>(mesh->type);
                                    EditorWidgets::PropertyLabel("Mesh Type");
                                    if (ImGui::Combo("##MeshType", &typeIdx, typeNames, IM_ARRAYSIZE(typeNames))) {
                                        mesh->type = static_cast<MeshType>(typeIdx);
                                    }

                                    EditorWidgets::PropertyLabel("Asset Path");
                                    char pathBuf[256]{};
                                    std::snprintf(pathBuf, sizeof(pathBuf), "%s", mesh->assetPath.c_str());
                                    ImGui::SetNextItemWidth(-122.0f);
                                    if (ImGui::InputTextWithHint("##MeshAsset", "glTF/GLB virtual path", pathBuf, sizeof(pathBuf))) {
                                        mesh->assetPath = pathBuf;
                                    }
                                    ImGui::SameLine();
                                    if (ImGui::Button("Import...", ImVec2(64.0f, 0.0f)) && ctx.importAssetDialogFn) {
                                        const entt::entity targetEntity = ctx.selectedEntity;
                                        const std::filesystem::path targetDir = ctx.contentCurrentDir.empty()
                                            ? VFS::GetContentRoot()
                                            : ctx.contentCurrentDir;
                                        ctx.importAssetDialogFn(targetDir, [&ctx, targetEntity](const std::filesystem::path& importedPath) {
                                            if (!ctx.engine) {
                                                return;
                                            }
                                            auto& reg = ctx.engine->GetActiveScene().GetRegistry();
                                            if (reg.valid(targetEntity)) {
                                                if (auto* mc = reg.try_get<MeshComponent>(targetEntity)) {
                                                    mc->assetPath = VFS::ToVirtual(importedPath);
                                                }
                                            }
                                        });
                                    }
                                    ImGui::SameLine();
                                    if (ImGui::Button("Clear", ImVec2(-1.0f, 0.0f))) {
                                        mesh->assetPath.clear();
                                    }

                                    EditorWidgets::PropertyLabel("Base Color");
                                    ImGui::ColorEdit4("##BaseColor", &mesh->color.x);

                                    EditorWidgets::PropertyLabel("Visible");
                                    ImGui::Checkbox("##MeshVisible", &mesh->visible);

                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }
                    }

                    if ((showAll || m_SelectedComponent == ComponentFilter::Light)) {
                        if (auto* light = registry.try_get<LightComponent>(ctx.selectedEntity)) {
                            if (ImGui::CollapsingHeader("Light", ImGuiTreeNodeFlags_DefaultOpen)) {
                                if (EditorWidgets::BeginPropertyTable("LightTable", 104.0f)) {
                                    EditorWidgets::PropertyLabel("Color");
                                    ImGui::ColorEdit3("##LightColor", &light->color.x);

                                    EditorWidgets::PropertyLabel("Intensity");
                                    ImGui::DragFloat("##LightIntensity", &light->intensity, 0.05f, 0.0f, 10.0f, "%.2f");

                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }
                    }

                    if ((showAll || m_SelectedComponent == ComponentFilter::Camera)) {
                        if (auto* cam = registry.try_get<CameraComponent>(ctx.selectedEntity)) {
                            if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen)) {
                                if (EditorWidgets::BeginPropertyTable("CameraTable", 104.0f)) {
                                    EditorWidgets::PropertyLabel("FOV");
                                    ImGui::SliderFloat("##CameraFOV", &cam->fovDegrees, 25.0f, 120.0f, "%.1f");

                                    EditorWidgets::PropertyLabel("Primary");
                                    ImGui::Checkbox("##CameraPrimary", &cam->primary);

                                    EditorWidgets::EndPropertyTable();
                                }
                            }
                        }
                    }

                    if ((showAll || m_SelectedComponent == ComponentFilter::Rotator)) {
                        if (auto* rot = registry.try_get<RotatorComponent>(ctx.selectedEntity)) {
                            if (ImGui::CollapsingHeader("Rotator", ImGuiTreeNodeFlags_DefaultOpen)) {
                                if (EditorWidgets::BeginPropertyTable("RotatorTable", 104.0f)) {
                                    EditorWidgets::PropertyVec3("Speed (deg/s)", &rot->angularVelocityDeg.x, 0.0f, 1.0f);

                                    EditorWidgets::PropertyLabel("Enabled");
                                    ImGui::Checkbox("##RotatorEnabled", &rot->enabled);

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
