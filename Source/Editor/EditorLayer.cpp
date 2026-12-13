#include "Editor/EditorLayer.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_sdl3.h>
#include <SDL3/SDL.h>

#include <ImGui/interface/ImGuiImplDiligent.hpp>
#include <Graphics/GraphicsEngine/interface/DeviceContext.h>
#include <Graphics/GraphicsEngine/interface/RenderDevice.h>
#include <Graphics/GraphicsEngine/interface/SwapChain.h>

#include "Runtime/Core/Events.h"
#include "Runtime/Core/Log.h"
#include "Runtime/Engine/RvelentEngine.h"
#include "Runtime/Graphics/Mesh.h"
#include "Runtime/Interfaces/IInputSystem.h"
#include "Runtime/Scene/Components.h"
#include "Runtime/UI/TetherHost.h"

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

    EditorLayer::EditorLayer() : Layer("EditorLayer") {}

    EditorLayer::~EditorLayer() = default;

    void EditorLayer::OnAttach(RvelentEngine& engine) {
        m_Engine = &engine;

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

        auto* sdlWindow = static_cast<SDL_Window*>(engine.GetWindow().GetNativeWindow());
        const float dpiScale = std::max(1.0f, SDL_GetWindowDisplayScale(sdlWindow));

#if defined(_WIN32)
        constexpr const char* kFontPath = "C:/Windows/Fonts/verdana.ttf";
        if (std::filesystem::exists(kFontPath)) {
            ImFontConfig fontCfg;
            fontCfg.OversampleH = 4;
            fontCfg.OversampleV = 4;
            fontCfg.PixelSnapH = false;
            fontCfg.RasterizerMultiply = 1.1f;
            io.Fonts->AddFontFromFileTTF(kFontPath, 16.5f * dpiScale, &fontCfg);
            io.FontGlobalScale = 1.0f / dpiScale;
        }
#endif

        ApplyEditorTheme();

        ImGui_ImplSDL3_InitForOther(sdlWindow);

        auto* device = static_cast<Diligent::IRenderDevice*>(engine.GetRenderer().GetNativeDevice());
        auto* swapChain = static_cast<Diligent::ISwapChain*>(engine.GetRenderer().GetNativeSwapChain());
        const auto& scDesc = swapChain->GetDesc();

        Diligent::ImGuiDiligentCreateInfo imguiCI{device, scDesc};
        m_ImGuiDiligent = std::make_unique<Diligent::ImGuiImplDiligent>(imguiCI);

        auto& scene = engine.GetActiveScene();
        auto& reg = scene.GetRegistry();

        auto cam = scene.CreateEntity("Main Camera");
        reg.get<TransformComponent>(cam).position = {0.0f, 2.8f, 6.2f};
        reg.get<TransformComponent>(cam).rotationEuler = {-16.0f, -90.0f, 0.0f};
        reg.emplace<CameraComponent>(cam);

        auto sun = scene.CreateEntity("Directional Light");
        reg.get<TransformComponent>(sun).rotationEuler = {25.0f, 35.0f, 0.0f};
        reg.emplace<LightComponent>(sun);

        auto torus = scene.CreateEntity("Hero Torus");
        reg.get<TransformComponent>(torus).position = {0.0f, 1.5f, 0.0f};
        reg.emplace<MeshComponent>(torus, MeshPreset::Torus, MeshType::Static, glm::vec4{0.20f, 0.65f, 0.98f, 1.0f});
        reg.emplace<RotatorComponent>(torus, glm::vec3{20.0f, 45.0f, 10.0f});

        auto sphere = scene.CreateEntity("Orbit Sphere");
        reg.get<TransformComponent>(sphere).position = {-2.4f, 1.1f, 0.0f};
        reg.emplace<MeshComponent>(sphere, MeshPreset::Sphere, MeshType::Static, glm::vec4{0.95f, 0.55f, 0.22f, 1.0f});
        reg.emplace<RotatorComponent>(sphere, glm::vec3{0.0f, 60.0f, 0.0f});

        auto cube = scene.CreateEntity("Orbit Cube");
        reg.get<TransformComponent>(cube).position = {2.4f, 1.1f, 0.0f};
        reg.emplace<MeshComponent>(cube, MeshPreset::Cube, MeshType::Static, glm::vec4{0.30f, 0.85f, 0.55f, 1.0f});
        reg.emplace<RotatorComponent>(cube, glm::vec3{15.0f, -50.0f, 0.0f});

        auto cone = scene.CreateEntity("Accent Cone");
        reg.get<TransformComponent>(cone).position = {0.0f, 0.65f, -2.5f};
        reg.emplace<MeshComponent>(cone, MeshPreset::Cone, MeshType::Static, glm::vec4{0.85f, 0.35f, 0.75f, 1.0f});

        m_SelectedEntity = torus;
        m_ResetLayout = !std::filesystem::exists("imgui.ini");

        engine.GetEventBus().Sink<KeyPressedEvent>().connect<&EditorLayer::OnKeyPressed>(this);
        engine.GetEventBus().Sink<EntitySelectedEvent>().connect<&EditorLayer::OnEntitySelected>(this);

        RV_INFO("EditorLayer attached (DPI scale: {:.2f})", dpiScale);
    }

    void EditorLayer::OnDetach() {
        if (m_Engine) {
            m_Engine->GetEventBus().Sink<KeyPressedEvent>().disconnect<&EditorLayer::OnKeyPressed>(this);
            m_Engine->GetEventBus().Sink<EntitySelectedEvent>().disconnect<&EditorLayer::OnEntitySelected>(this);
        }
        ImGui_ImplSDL3_Shutdown();
        m_ImGuiDiligent.reset();
        if (ImGui::GetCurrentContext()) {
            ImGui::DestroyContext();
        }
        m_Engine = nullptr;
    }

    void EditorLayer::OnKeyPressed(const KeyPressedEvent& e) {
        if (e.repeat || !m_Engine || !m_ViewportHovered) {
            return;
        }
        if (e.key == KeyCode::F && m_SelectedEntity != entt::null) {
            auto& reg = m_Engine->GetActiveScene().GetRegistry();
            if (auto* targetTr = reg.try_get<TransformComponent>(m_SelectedEntity)) {
                auto camView = reg.view<TransformComponent, CameraComponent>();
                for (auto c : camView) {
                    if (camView.get<CameraComponent>(c).primary) {
                        auto& camTr = camView.get<TransformComponent>(c);
                        camTr.position = targetTr->position + glm::vec3{0.0f, 1.4f, 4.2f};
                        camTr.rotationEuler = {-18.0f, -90.0f, 0.0f};
                        break;
                    }
                }
            }
        }
    }

    void EditorLayer::OnEntitySelected(const EntitySelectedEvent& e) {
        m_SelectedEntity = e.entity;
    }

    void EditorLayer::OnUpdate(float deltaTime) {
        if (!m_Engine || !m_ViewportHovered) {
            return;
        }

        const auto& input = m_Engine->GetInput();
        auto& reg = m_Engine->GetActiveScene().GetRegistry();

        TransformComponent* camTr = nullptr;
        auto camView = reg.view<TransformComponent, CameraComponent>();
        for (auto e : camView) {
            if (camView.get<CameraComponent>(e).primary) {
                camTr = &camView.get<TransformComponent>(e);
                break;
            }
        }
        if (!camTr) {
            return;
        }

        const float pitchRad = glm::radians(camTr->rotationEuler.x);
        const float yawRad = glm::radians(camTr->rotationEuler.y);
        const glm::vec3 forward = glm::normalize(glm::vec3{
            std::cos(pitchRad) * std::cos(yawRad),
            std::sin(pitchRad),
            std::cos(pitchRad) * std::sin(yawRad)
        });
        const glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3{0.0f, 1.0f, 0.0f}));
        const glm::vec3 up{0.0f, 1.0f, 0.0f};

        // Scroll wheel dolly along camera forward
        const float scrollY = input.GetScrollDelta().y;
        if (std::abs(scrollY) > 0.001f) {
            camTr->position += forward * (scrollY * 0.65f);
        }

        // Right-click + drag to look, plus WASD/QE fly navigation
        if (input.IsMouseButtonDown(MouseButton::Right)) {
            const glm::vec2 delta = input.GetMouseDelta();
            constexpr float sensitivity = 0.18f;
            camTr->rotationEuler.y += delta.x * sensitivity;
            camTr->rotationEuler.x = std::clamp(camTr->rotationEuler.x - delta.y * sensitivity, -89.0f, 89.0f);

            const float speed = (input.IsKeyDown(KeyCode::LeftShift) ? 10.0f : 4.0f) * deltaTime;
            if (input.IsKeyDown(KeyCode::W)) camTr->position += forward * speed;
            if (input.IsKeyDown(KeyCode::S)) camTr->position -= forward * speed;
            if (input.IsKeyDown(KeyCode::D)) camTr->position += right * speed;
            if (input.IsKeyDown(KeyCode::A)) camTr->position -= right * speed;
            if (input.IsKeyDown(KeyCode::E)) camTr->position += up * speed;
            if (input.IsKeyDown(KeyCode::Q)) camTr->position -= up * speed;
        }
    }

    void EditorLayer::OnRawEvent(const void* nativeEvent) {
        if (nativeEvent) {
            ImGui_ImplSDL3_ProcessEvent(static_cast<const SDL_Event*>(nativeEvent));
        }
    }

    void EditorLayer::ApplyEditorTheme() {
        ImGuiStyle& style = ImGui::GetStyle();
        style.WindowRounding = 0.0f;
        style.ChildRounding = 2.0f;
        style.FrameRounding = 3.0f;
        style.GrabRounding = 2.0f;
        style.PopupRounding = 3.0f;
        style.TabRounding = 3.0f;
        style.WindowBorderSize = 1.0f;
        style.FrameBorderSize = 1.0f;
        style.TabBarBorderSize = 1.0f;
        style.WindowPadding = ImVec2(8.0f, 8.0f);
        style.FramePadding = ImVec2(6.0f, 4.0f);
        style.ItemSpacing = ImVec2(6.0f, 5.0f);

        const ImVec4 accent      = ImVec4(0.12f, 0.56f, 0.98f, 1.00f);
        const ImVec4 accentHover = ImVec4(0.24f, 0.64f, 1.00f, 1.00f);

        ImVec4* c = style.Colors;
        c[ImGuiCol_Text]                 = ImVec4(0.90f, 0.91f, 0.93f, 1.00f);
        c[ImGuiCol_TextDisabled]         = ImVec4(0.50f, 0.52f, 0.56f, 1.00f);
        c[ImGuiCol_WindowBg]             = ImVec4(0.115f, 0.118f, 0.128f, 1.00f);
        c[ImGuiCol_ChildBg]              = ImVec4(0.098f, 0.100f, 0.110f, 1.00f);
        c[ImGuiCol_PopupBg]              = ImVec4(0.135f, 0.138f, 0.150f, 0.98f);
        c[ImGuiCol_Border]               = ImVec4(0.20f, 0.21f, 0.23f, 1.00f);
        c[ImGuiCol_FrameBg]              = ImVec4(0.075f, 0.078f, 0.085f, 1.00f);
        c[ImGuiCol_FrameBgHovered]       = ImVec4(0.17f, 0.175f, 0.195f, 1.00f);
        c[ImGuiCol_FrameBgActive]        = ImVec4(0.21f, 0.22f, 0.25f, 1.00f);
        c[ImGuiCol_TitleBg]              = ImVec4(0.085f, 0.088f, 0.095f, 1.00f);
        c[ImGuiCol_TitleBgActive]        = ImVec4(0.135f, 0.138f, 0.150f, 1.00f);
        c[ImGuiCol_TitleBgCollapsed]     = ImVec4(0.085f, 0.088f, 0.095f, 0.85f);
        c[ImGuiCol_MenuBarBg]            = ImVec4(0.09f, 0.092f, 0.102f, 1.00f);
        c[ImGuiCol_ScrollbarBg]          = ImVec4(0.085f, 0.088f, 0.095f, 1.00f);
        c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.27f, 0.28f, 0.31f, 1.00f);
        c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.37f, 0.38f, 0.42f, 1.00f);
        c[ImGuiCol_CheckMark]            = accentHover;
        c[ImGuiCol_SliderGrab]           = ImVec4(0.32f, 0.34f, 0.38f, 1.00f);
        c[ImGuiCol_SliderGrabActive]     = accent;
        c[ImGuiCol_Button]               = ImVec4(0.18f, 0.19f, 0.215f, 1.00f);
        c[ImGuiCol_ButtonHovered]        = ImVec4(0.25f, 0.27f, 0.31f, 1.00f);
        c[ImGuiCol_ButtonActive]         = accent;
        c[ImGuiCol_Header]               = ImVec4(accent.x, accent.y, accent.z, 0.42f);
        c[ImGuiCol_HeaderHovered]        = ImVec4(0.22f, 0.23f, 0.26f, 1.00f);
        c[ImGuiCol_HeaderActive]         = ImVec4(accent.x, accent.y, accent.z, 0.70f);
        c[ImGuiCol_Separator]            = ImVec4(0.20f, 0.21f, 0.23f, 1.00f);
        c[ImGuiCol_Tab]                  = ImVec4(0.095f, 0.098f, 0.108f, 1.00f);
        c[ImGuiCol_TabHovered]           = ImVec4(0.20f, 0.21f, 0.24f, 1.00f);
        c[ImGuiCol_TabSelected]          = ImVec4(0.175f, 0.180f, 0.198f, 1.00f);
        c[ImGuiCol_TabSelectedOverline]  = accent;
        c[ImGuiCol_TabDimmed]            = ImVec4(0.085f, 0.088f, 0.095f, 1.00f);
        c[ImGuiCol_TabDimmedSelected]    = ImVec4(0.14f, 0.145f, 0.16f, 1.00f);
        c[ImGuiCol_DockingPreview]       = ImVec4(accent.x, accent.y, accent.z, 0.55f);
        c[ImGuiCol_DockingEmptyBg]       = ImVec4(0.075f, 0.078f, 0.085f, 1.00f);
    }

    void EditorLayer::BuildDefaultDockLayout(unsigned int dockspaceId) {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::DockBuilderRemoveNode(dockspaceId);
        ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspaceId, viewport->WorkSize);

        ImGuiID dockMain = dockspaceId;
        // Split Right first so Details spans full editor height
        ImGuiID dockRight = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Right, 0.24f, nullptr, &dockMain);
        ImGuiID dockBottom = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Down, 0.24f, nullptr, &dockMain);
        ImGuiID dockLeft = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Left, 0.22f, nullptr, &dockMain);

        ImGui::DockBuilderDockWindow("Outliner", dockLeft);
        ImGui::DockBuilderDockWindow("Details", dockRight);
        ImGui::DockBuilderDockWindow("Output Log", dockBottom);
        ImGui::DockBuilderDockWindow("Viewport", dockMain);

        ImGui::DockBuilderFinish(dockspaceId);
    }

    void EditorLayer::OnUIRender() {
        if (!m_ImGuiDiligent || !m_Engine) {
            return;
        }

        auto* context = static_cast<Diligent::IDeviceContext*>(m_Engine->GetRenderer().GetNativeContext());
        auto* swapChain = static_cast<Diligent::ISwapChain*>(m_Engine->GetRenderer().GetNativeSwapChain());
        const auto& scDesc = swapChain->GetDesc();

        ImGui_ImplSDL3_NewFrame();
        m_ImGuiDiligent->NewFrame(scDesc.Width, scDesc.Height, scDesc.PreTransform);

        DrawMainMenuBar();
        DrawBottomStatusBar();

        ImGuiDockNodeFlags dockFlags = ImGuiDockNodeFlags_PassthruCentralNode;
        if (m_LockLayout) {
            dockFlags |= ImGuiDockNodeFlags_NoResize | ImGuiDockNodeFlags_NoUndocking;
        }

        const ImGuiID dockspaceId = ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), dockFlags);
        if (m_ResetLayout || ImGui::DockBuilderGetNode(dockspaceId) == nullptr) {
            BuildDefaultDockLayout(dockspaceId);
            m_ResetLayout = false;
        }

        DrawOutliner();
        DrawDetails();
        DrawOutputLog();
        DrawViewport();

        ImGui::Render();
        m_ImGuiDiligent->Render(context);
    }

    void EditorLayer::DrawMainMenuBar() {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 8.0f));
        if (ImGui::BeginMainMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                ImGui::MenuItem("New Scene", "Ctrl+N");
                ImGui::MenuItem("Open Scene...", "Ctrl+O");
                ImGui::Separator();
                if (ImGui::MenuItem("Exit", "Alt+F4")) {
                    SDL_Event quitEvent{};
                    quitEvent.type = SDL_EVENT_QUIT;
                    SDL_PushEvent(&quitEvent);
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Edit")) {
                ImGui::MenuItem("Undo", "Ctrl+Z");
                ImGui::MenuItem("Redo", "Ctrl+Y");
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Window")) {
                ImGui::MenuItem("Lock Layout", nullptr, &m_LockLayout);
                if (ImGui::MenuItem("Reset Default Layout")) {
                    m_ResetLayout = true;
                }
                ImGui::Separator();
                ImGui::MenuItem("Outliner", nullptr, true);
                ImGui::MenuItem("Details", nullptr, true);
                ImGui::MenuItem("Output Log", nullptr, true);
                ImGui::EndMenu();
            }

            char rightText[128]{};
            std::snprintf(rightText, sizeof(rightText), "Rvelent Engine  |  C++23  |  %.*s",
                          static_cast<int>(m_Engine->GetRenderer().GetBackendName().size()),
                          m_Engine->GetRenderer().GetBackendName().data());
            const float textW = ImGui::CalcTextSize(rightText).x;
            const float targetX = ImGui::GetWindowWidth() - textW - 16.0f;
            if (targetX > ImGui::GetCursorPosX() + 12.0f) {
                ImGui::SetCursorPosX(targetX);
            }
            ImGui::TextDisabled("%s", rightText);

            ImGui::EndMainMenuBar();
        }
        ImGui::PopStyleVar();
    }

    void EditorLayer::DrawBottomStatusBar() {
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 4.0f));
        if (ImGui::BeginViewportSideBar("##BottomStatusBar", ImGui::GetMainViewport(), ImGuiDir_Down, 26.0f, flags)) {
            if (ImGui::BeginMenuBar()) {
                const auto entityCount = m_Engine->GetActiveScene().GetRegistry().storage<entt::entity>().size();
                ImGui::TextDisabled("Ready   |   Entities: %zu   |   Layout: %s",
                                    entityCount,
                                    m_LockLayout ? "Locked" : "Unlocked");

                char rightStatus[96]{};
                std::snprintf(rightStatus, sizeof(rightStatus), "D3D12   |   %.0f FPS", ImGui::GetIO().Framerate);
                const float textW = ImGui::CalcTextSize(rightStatus).x;
                const float targetX = ImGui::GetWindowWidth() - textW - 16.0f;
                if (targetX > ImGui::GetCursorPosX() + 12.0f) {
                    ImGui::SetCursorPosX(targetX);
                }
                ImGui::TextDisabled("%s", rightStatus);

                ImGui::EndMenuBar();
            }
        }
        ImGui::End();
        ImGui::PopStyleVar();
    }

    void EditorLayer::DrawOutliner() {
        ImGui::Begin("Outliner");
        auto& registry = m_Engine->GetActiveScene().GetRegistry();

        ImGui::SetNextItemWidth(-96.0f);
        ImGui::InputTextWithHint("##Filter", "Search entities...", m_OutlinerFilter, sizeof(m_OutlinerFilter));
        ImGui::SameLine();
        if (ImGui::Button("+ Add Entity", ImVec2(-1.0f, 0.0f))) {
            m_SelectedEntity = m_Engine->GetActiveScene().CreateEntity("Entity");
        }
        ImGui::Separator();

        auto view = registry.view<TagComponent>();
        for (auto entity : view) {
            const auto& tag = view.get<TagComponent>(entity);
            if (m_OutlinerFilter[0] != '\0') {
                std::string nameLower = tag.tag;
                std::string filterLower = m_OutlinerFilter;
                std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                std::transform(filterLower.begin(), filterLower.end(), filterLower.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                if (nameLower.find(filterLower) == std::string::npos) {
                    continue;
                }
            }

            const char* typeTag = "Entity";
            if (registry.all_of<CameraComponent>(entity)) typeTag = "Camera";
            else if (registry.all_of<LightComponent>(entity)) typeTag = "Light";
            else if (registry.all_of<MeshComponent>(entity)) typeTag = "Mesh";

            char rowLabel[192]{};
            std::snprintf(rowLabel, sizeof(rowLabel), "%s  [%s]", tag.tag.c_str(), typeTag);

            ImGui::PushID(static_cast<int>(entt::to_integral(entity)));
            const bool selected = (m_SelectedEntity == entity);
            if (ImGui::Selectable(rowLabel, selected)) {
                m_Engine->GetEventBus().Trigger(EntitySelectedEvent{entity});
            }
            ImGui::PopID();
        }
        ImGui::End();
    }

    void EditorLayer::DrawDetails() {
        ImGui::Begin("Details");
        auto& registry = m_Engine->GetActiveScene().GetRegistry();

        if (m_SelectedEntity != entt::null && registry.valid(m_SelectedEntity)) {
            ImGui::PushID(static_cast<int>(entt::to_integral(m_SelectedEntity)));

            if (auto* tag = registry.try_get<TagComponent>(m_SelectedEntity)) {
                char buf[128]{};
                std::snprintf(buf, sizeof(buf), "%s", tag->tag.c_str());
                ImGui::SetNextItemWidth(-122.0f);
                if (ImGui::InputText("##EntityName", buf, sizeof(buf))) {
                    tag->tag = buf;
                }
            }

            ImGui::SameLine();
            if (ImGui::Button("+ Add Component", ImVec2(-1.0f, 0.0f))) {
                ImGui::OpenPopup("AddComponentPopup");
            }

            if (ImGui::BeginPopup("AddComponentPopup")) {
                if (!registry.all_of<MeshComponent>(m_SelectedEntity) && ImGui::MenuItem("Mesh Component")) {
                    registry.emplace<MeshComponent>(m_SelectedEntity);
                }
                if (!registry.all_of<LightComponent>(m_SelectedEntity) && ImGui::MenuItem("Light Component")) {
                    registry.emplace<LightComponent>(m_SelectedEntity);
                }
                if (!registry.all_of<CameraComponent>(m_SelectedEntity) && ImGui::MenuItem("Camera Component")) {
                    registry.emplace<CameraComponent>(m_SelectedEntity);
                }
                if (!registry.all_of<RotatorComponent>(m_SelectedEntity) && ImGui::MenuItem("Rotator Component")) {
                    registry.emplace<RotatorComponent>(m_SelectedEntity);
                }
                ImGui::EndPopup();
            }

            ImGui::Spacing();
            if (auto* transform = registry.try_get<TransformComponent>(m_SelectedEntity)) {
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

            if (auto* mesh = registry.try_get<MeshComponent>(m_SelectedEntity)) {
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

                    ImGui::ColorEdit4("Base Color", &mesh->color.x);
                    ImGui::Checkbox("Visible", &mesh->visible);
                }
            }

            if (auto* light = registry.try_get<LightComponent>(m_SelectedEntity)) {
                if (ImGui::CollapsingHeader("Light", ImGuiTreeNodeFlags_DefaultOpen)) {
                    ImGui::ColorEdit3("Color", &light->color.x);
                    ImGui::DragFloat("Intensity", &light->intensity, 0.05f, 0.0f, 10.0f);
                }
            }

            if (auto* cam = registry.try_get<CameraComponent>(m_SelectedEntity)) {
                if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen)) {
                    ImGui::SliderFloat("FOV", &cam->fovDegrees, 25.0f, 120.0f);
                    ImGui::Checkbox("Primary", &cam->primary);
                }
            }

            if (auto* rot = registry.try_get<RotatorComponent>(m_SelectedEntity)) {
                if (ImGui::CollapsingHeader("Rotator", ImGuiTreeNodeFlags_DefaultOpen)) {
                    ImGui::DragFloat3("Speed (deg/s)", &rot->angularVelocityDeg.x, 1.0f);
                    ImGui::Checkbox("Enabled", &rot->enabled);
                }
            }

            ImGui::PopID();
        } else {
            ImGui::TextDisabled("Select an entity in the Outliner.");
        }

        ImGui::End();
    }

    void EditorLayer::DrawOutputLog() {
        ImGui::Begin("Output Log");
        ImGui::TextDisabled("[RVELENT] Engine initialized (C++23, DiligentEngine D3D12)");
        ImGui::TextDisabled("[RVELENT] ECS Registry active (EnTT + SceneSystem + Runtime UI ECS)");
        ImGui::Text("Viewport: %ux%u   |   Mesh Presets: Cube, Sphere, Torus, Cone, Plane",
                    m_Engine->GetWindow().GetWidth(),
                    m_Engine->GetWindow().GetHeight());
        ImGui::End();
    }

    void EditorLayer::DrawViewport() {
        ImGuiWindowClass vpWinClass;
        vpWinClass.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_NoTabBar;
        ImGui::SetNextWindowClass(&vpWinClass);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("Viewport");
        ImGui::PopStyleVar();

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

            const auto rects = TetherHost::EvaluateOverlay(
                barAvail.x, barAvail.y, localMouseX, localMouseY, mouseClicked, ImGui::GetIO().Framerate);

            const auto tbState = TetherHost::GetToolbarState();
            m_Engine->GetRenderer().SetScenePaused(!tbState.isPlaying);
            m_Engine->GetRenderer().SetGridVisible(tbState.showGrid);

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
        }
        ImGui::EndChild();

        const ImVec2 sceneAvail = ImGui::GetContentRegionAvail();
        if (sceneAvail.x >= 64.0f && sceneAvail.y >= 64.0f) {
            m_Engine->GetRenderer().ResizeViewport(static_cast<uint32_t>(sceneAvail.x), static_cast<uint32_t>(sceneAvail.y));
        }
        if (void* vpTex = m_Engine->GetRenderer().GetViewportTexture()) {
            if (sceneAvail.x > 0.0f && sceneAvail.y > 0.0f) {
                ImGui::Image(reinterpret_cast<ImTextureID>(vpTex), sceneAvail);
                m_ViewportHovered = ImGui::IsItemHovered();
            } else {
                m_ViewportHovered = false;
            }
        } else {
            m_ViewportHovered = false;
        }

        ImGui::End();
    }

}
