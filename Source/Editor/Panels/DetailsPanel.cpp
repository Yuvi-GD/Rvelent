#include "Editor/Panels/DetailsPanel.h"

#include <algorithm>
#include <cstdio>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Runtime/Engine/Assets/Mesh.h"
#include "Runtime/Engine/Core/RvelentEngine.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"

namespace Rvelent {

    namespace {
        bool DrawVec3Control(const char* label, float* values, float resetValue = 0.0f, float speed = 0.05f) {
            bool changed = false;
            ImGui::PushID(label);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(label);

            ImGui::TableSetColumnIndex(1);
            const float avail = ImGui::GetContentRegionAvail().x;
            const float lineH = ImGui::GetFrameHeight();
            const float btnW = lineH * 0.85f;
            const float itemW = std::max(36.0f, (avail - btnW * 3.0f - 10.0f) / 3.0f);

            auto drawAxis = [&](const char* axis, float& val, ImVec4 col, ImVec4 colHover) {
                ImGui::PushStyleColor(ImGuiCol_Button, col);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colHover);
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, col);
                if (ImGui::Button(axis, ImVec2(btnW, lineH))) {
                    val = resetValue;
                    changed = true;
                }
                ImGui::PopStyleColor(3);
                ImGui::SameLine(0.0f, 2.0f);
                ImGui::SetNextItemWidth(itemW);
                ImGui::PushID(axis);
                if (ImGui::DragFloat("##v", &val, speed, 0.0f, 0.0f, "%.2f")) {
                    changed = true;
                }
                ImGui::PopID();
            };

            drawAxis("X", values[0], ImVec4(0.72f, 0.18f, 0.18f, 1.0f), ImVec4(0.85f, 0.25f, 0.25f, 1.0f));
            ImGui::SameLine(0.0f, 4.0f);
            drawAxis("Y", values[1], ImVec4(0.18f, 0.60f, 0.22f, 1.0f), ImVec4(0.25f, 0.72f, 0.30f, 1.0f));
            ImGui::SameLine(0.0f, 4.0f);
            drawAxis("Z", values[2], ImVec4(0.16f, 0.44f, 0.80f, 1.0f), ImVec4(0.24f, 0.56f, 0.94f, 1.0f));

            ImGui::PopID();
            return changed;
        }
    }

    void DetailsPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open || !ctx.engine) {
            return;
        }

        if (ImGui::Begin("Details", &m_Open)) {
            auto& scene = ctx.engine->GetActiveScene();
            auto& registry = scene.GetRegistry();

            if (ctx.selectedEntity != entt::null && registry.valid(ctx.selectedEntity)) {
                ImGui::PushID(static_cast<int>(entt::to_integral(ctx.selectedEntity)));
                const bool isSceneRoot = registry.all_of<SceneSettingsComponent>(ctx.selectedEntity);

                if (auto* tag = registry.try_get<TagComponent>(ctx.selectedEntity)) {
                    char buf[128]{};
                    std::snprintf(buf, sizeof(buf), "%s", tag->tag.c_str());
                    ImGui::SetNextItemWidth(isSceneRoot ? -1.0f : -122.0f);
                    if (ImGui::InputText("##EntityName", buf, sizeof(buf))) {
                        tag->tag = buf;
                    }
                }

                if (!isSceneRoot) {
                    ImGui::SameLine();
                    if (ImGui::Button("+ Add Component", ImVec2(-1.0f, 0.0f))) {
                        ImGui::OpenPopup("AddComponentPopup");
                    }

                    if (ImGui::BeginPopup("AddComponentPopup")) {
                        if (!registry.all_of<MeshComponent>(ctx.selectedEntity) && ImGui::MenuItem("Mesh Component")) {
                            registry.emplace<MeshComponent>(ctx.selectedEntity);
                        }
                        if (!registry.all_of<LightComponent>(ctx.selectedEntity) && ImGui::MenuItem("Light Component")) {
                            registry.emplace<LightComponent>(ctx.selectedEntity);
                        }
                        if (!registry.all_of<CameraComponent>(ctx.selectedEntity) && ImGui::MenuItem("Camera Component")) {
                            registry.emplace<CameraComponent>(ctx.selectedEntity);
                        }
                        if (!registry.all_of<RotatorComponent>(ctx.selectedEntity) && ImGui::MenuItem("Rotator Component")) {
                            registry.emplace<RotatorComponent>(ctx.selectedEntity);
                        }
                        ImGui::EndPopup();
                    }

                    if (const auto* hier = registry.try_get<HierarchyComponent>(ctx.selectedEntity); hier && hier->parent != entt::null && registry.valid(hier->parent)) {
                        const auto* pTag = registry.try_get<TagComponent>(hier->parent);
                        ImGui::TextDisabled("Parent: %s   (Children: %u)", pTag ? pTag->tag.c_str() : "Entity", hier->childrenCount);
                        ImGui::SameLine();
                        if (ImGui::SmallButton("Detach")) {
                            scene.DetachFromParent(ctx.selectedEntity);
                        }
                    }
                }

                ImGui::Spacing();

                if (auto* sceneSettings = registry.try_get<SceneSettingsComponent>(ctx.selectedEntity)) {
                    if (ImGui::CollapsingHeader("Scene Settings", ImGuiTreeNodeFlags_DefaultOpen)) {
                        if (ImGui::BeginTable("SceneSettingsTable", 2, ImGuiTableFlags_SizingStretchProp)) {
                            ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 112.0f);
                            ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            ImGui::AlignTextToFramePadding();
                            ImGui::TextUnformatted("Controller");
                            ImGui::TableSetColumnIndex(1);
                            char ctrlBuf[128]{};
                            std::snprintf(ctrlBuf, sizeof(ctrlBuf), "%s", sceneSettings->controllerName.c_str());
                            ImGui::SetNextItemWidth(-1.0f);
                            if (ImGui::InputText("##SceneCtrl", ctrlBuf, sizeof(ctrlBuf))) {
                                sceneSettings->controllerName = ctrlBuf;
                            }

                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            ImGui::AlignTextToFramePadding();
                            ImGui::TextUnformatted("Sky Color");
                            ImGui::TableSetColumnIndex(1);
                            ImGui::SetNextItemWidth(-1.0f);
                            ImGui::ColorEdit3("##SkyClearColor", &sceneSettings->skyClearColor.x);

                            DrawVec3Control("Gravity", &sceneSettings->gravity.x, 0.0f, 0.1f);

                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            ImGui::AlignTextToFramePadding();
                            ImGui::TextUnformatted("Notes");
                            ImGui::TableSetColumnIndex(1);
                            char descBuf[256]{};
                            std::snprintf(descBuf, sizeof(descBuf), "%s", sceneSettings->description.c_str());
                            ImGui::SetNextItemWidth(-1.0f);
                            if (ImGui::InputText("##SceneNotes", descBuf, sizeof(descBuf))) {
                                sceneSettings->description = descBuf;
                            }

                            ImGui::EndTable();
                        }
                    }
                }

                if (!isSceneRoot) {
                    if (auto* transform = registry.try_get<TransformComponent>(ctx.selectedEntity)) {
                        if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
                            if (ImGui::BeginTable("TransformTable", 2, ImGuiTableFlags_SizingStretchProp)) {
                                ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 72.0f);
                                ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
                                DrawVec3Control("Location", &transform->position.x, 0.0f, 0.05f);
                                DrawVec3Control("Rotation", &transform->rotationEuler.x, 0.0f, 0.5f);
                                DrawVec3Control("Scale", &transform->scale.x, 1.0f, 0.02f);
                                ImGui::EndTable();
                            }
                        }
                    }
                }

                if (auto* mesh = registry.try_get<MeshComponent>(ctx.selectedEntity)) {
                    if (ImGui::CollapsingHeader("Mesh", ImGuiTreeNodeFlags_DefaultOpen)) {
                        const char* presetNames[] = {"Cube", "Sphere", "Torus", "Cone", "Plane"};
                        int presetIdx = static_cast<int>(mesh->preset);
                        if (ImGui::Combo("Preset", &presetIdx, presetNames, IM_ARRAYSIZE(presetNames))) {
                            mesh->preset = static_cast<MeshPreset>(presetIdx);
                        }

                        const char* typeNames[] = {"Static", "Dynamic", "Skeletal"};
                        int typeIdx = static_cast<int>(mesh->type);
                        if (ImGui::Combo("Mesh Type", &typeIdx, typeNames, IM_ARRAYSIZE(typeNames))) {
                            mesh->type = static_cast<MeshType>(typeIdx);
                        }

                        char pathBuf[256]{};
                        std::snprintf(pathBuf, sizeof(pathBuf), "%s", mesh->assetPath.c_str());
                        ImGui::SetNextItemWidth(-64.0f);
                        if (ImGui::InputTextWithHint("##MeshAsset", "glTF/GLB virtual path (optional)", pathBuf, sizeof(pathBuf))) {
                            mesh->assetPath = pathBuf;
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Clear", ImVec2(-1.0f, 0.0f))) {
                            mesh->assetPath.clear();
                        }

                        ImGui::ColorEdit4("Base Color", &mesh->color.x);
                        ImGui::Checkbox("Visible", &mesh->visible);
                    }
                }

                if (auto* light = registry.try_get<LightComponent>(ctx.selectedEntity)) {
                    if (ImGui::CollapsingHeader("Light", ImGuiTreeNodeFlags_DefaultOpen)) {
                        ImGui::ColorEdit3("Color", &light->color.x);
                        ImGui::DragFloat("Intensity", &light->intensity, 0.05f, 0.0f, 10.0f);
                    }
                }

                if (auto* cam = registry.try_get<CameraComponent>(ctx.selectedEntity)) {
                    if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen)) {
                        ImGui::SliderFloat("FOV", &cam->fovDegrees, 25.0f, 120.0f);
                        ImGui::Checkbox("Primary", &cam->primary);
                    }
                }

                if (auto* rot = registry.try_get<RotatorComponent>(ctx.selectedEntity)) {
                    if (ImGui::CollapsingHeader("Rotator", ImGuiTreeNodeFlags_DefaultOpen)) {
                        ImGui::DragFloat3("Speed (deg/s)", &rot->angularVelocityDeg.x, 1.0f);
                        ImGui::Checkbox("Enabled", &rot->enabled);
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
