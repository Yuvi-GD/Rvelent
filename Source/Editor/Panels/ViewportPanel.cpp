#include "Editor/Panels/ViewportPanel.h"

#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Kernel/Services/EventBus.h"
#include "Kernel/KernelHost/RvelentEngine.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"
#include "Runtime/Engine/Scene/SceneSerializer.h"
#include "Interfaces/Render/IRenderer.h"
#include "Interfaces/UI/IUISystem.h"

namespace Rvelent {

    void ViewportPanel::OnDraw(EditorContext& ctx) {
        if (!ctx.engine) {
            return;
        }

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        const bool visible = ImGui::Begin("Viewport");
        ImGui::PopStyleVar();

        if (visible) {
            constexpr float kTopBarHeight = 36.0f;
            ImGui::BeginChild("ViewportTopBar", ImVec2(0.0f, kTopBarHeight), false,
                              ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
            {
                const ImVec2 barAvail = ImGui::GetContentRegionAvail();
                const ImVec2 origin = ImGui::GetCursorScreenPos();
                const ImVec2 mousePos = ImGui::GetMousePos();
                const float localMouseX = mousePos.x - origin.x;
                const float localMouseY = mousePos.y - origin.y;
                const bool mouseClicked = ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left);

                if (auto* ui = ctx.engine->GetServices().TryGet<IUISystem>()) {
                    const auto rects = ui->EvaluateOverlay(
                        barAvail.x, barAvail.y, localMouseX, localMouseY, mouseClicked, ImGui::GetIO().Framerate);

                    const auto tbState = ui->GetToolbarState();
                    if (ctx.syncPIEFn) {
                        ctx.syncPIEFn(tbState.isPlaying);
                    }
                    ctx.engine->GetRenderer().SetScenePaused(!tbState.isPlaying);
                    ctx.engine->GetRenderer().SetGridVisible(tbState.showGrid);
                    ctx.engine->GetRenderer().SetOrthographic(tbState.projection == ViewportProjection::Orthographic);
                    ctx.engine->GetRenderer().SetShadingMode(static_cast<uint8_t>(tbState.shading));

                    ImDrawList* drawList = ImGui::GetWindowDrawList();
                    for (const auto& r : rects) {
                        const ImVec2 p0(origin.x + r.x, origin.y + r.y);
                        const ImVec2 p1(p0.x + r.width, p0.y + r.height);
                        if (r.bgColor != 0) {
                            drawList->AddRectFilled(p0, p1, r.bgColor, r.rounding);
                        }
                        if (r.borderWidth > 0.0f && r.borderColor != 0) {
                            drawList->AddRect(p0, p1, r.borderColor, r.rounding, 0, r.borderWidth);
                        }
                        if (!r.label.empty()) {
                            const ImVec2 textSize = ImGui::CalcTextSize(r.label.c_str());
                            float tx = p0.x;
                            if (r.isButton) {
                                tx = p0.x + (r.width - textSize.x) * 0.5f;
                            } else if (r.alignRight) {
                                tx = p1.x - textSize.x;
                            }
                            const float ty = p0.y + (r.height - textSize.y) * 0.5f;
                            const ImU32 textCol = r.alignRight ? IM_COL32(160, 168, 182, 255) : IM_COL32(235, 240, 248, 255);
                            drawList->AddText(ImVec2(tx, ty), textCol, r.label.c_str());
                        }
                    }
                } else {
                    ctx.engine->GetRenderer().SetScenePaused(true);
                }
            }
            ImGui::EndChild();

            const ImVec2 sceneAvail = ImGui::GetContentRegionAvail();
            if (sceneAvail.x >= 64.0f && sceneAvail.y >= 64.0f) {
                ctx.engine->GetRenderer().ResizeViewport(static_cast<uint32_t>(sceneAvail.x), static_cast<uint32_t>(sceneAvail.y));
            }
            if (void* vpTex = ctx.engine->GetRenderer().GetViewportTexture()) {
                if (sceneAvail.x > 0.0f && sceneAvail.y > 0.0f) {
                    ImGui::Image(reinterpret_cast<ImTextureID>(vpTex), sceneAvail);
                    ctx.viewportHovered = ImGui::IsItemHovered();
                    if (ImGui::BeginDragDropTarget()) {
                        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("RVELENT_ASSET_MESH")) {
                            const char* vpath = static_cast<const char*>(payload->Data);
                            if (vpath && vpath[0] != '\0') {
                                auto& scene = ctx.engine->GetActiveScene();
                                const std::string before = SceneSerializer::SerializeToString(scene);
                                const std::filesystem::path p(vpath);
                                const auto spawned = scene.CreateEntity(p.stem().string());
                                auto& reg = scene.GetRegistry();
                                reg.get<TransformComponent>(spawned).position = {0.0f, 0.0f, 0.5f};
                                auto& mc = reg.emplace<MeshComponent>(spawned);
                                mc.assetPath = vpath;
                                mc.color = {1.0f, 1.0f, 1.0f, 1.0f};
                                if (ctx.commitSceneUndoFn) {
                                    ctx.commitSceneUndoFn("Drop Mesh in Viewport", before);
                                }
                                ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{static_cast<uint64_t>(entt::to_integral(spawned))});
                            }
                        }
                        ImGui::EndDragDropTarget();
                    }
                } else {
                    ctx.viewportHovered = false;
                }
            } else {
                ctx.viewportHovered = false;
            }
        } else {
            ctx.viewportHovered = false;
        }

        ImGui::End();
    }

}
