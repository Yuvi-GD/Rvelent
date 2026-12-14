#include "Editor/EditorLayer.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <vector>
#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_sdl3.h>
#include <SDL3/SDL.h>

#include <ImGui/interface/ImGuiImplDiligent.hpp>
#include <Graphics/GraphicsEngine/interface/DeviceContext.h>
#include <Graphics/GraphicsEngine/interface/RenderDevice.h>
#include <Graphics/GraphicsEngine/interface/SwapChain.h>

#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/Events/Events.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Assets/AssetManager.h"
#include "Runtime/Engine/Assets/Mesh.h"
#include "Runtime/Engine/Core/RvelentEngine.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/SceneSerializer.h"
#include "Runtime/Interfaces/Platform/IInputSystem.h"
#include "Runtime/Interfaces/UI/IUISystem.h"

namespace Rvelent {

    namespace {
        std::string ToLowerCopy(std::string_view text) {
            std::string result(text);
            std::transform(result.begin(), result.end(), result.begin(), [](unsigned char ch) {
                return static_cast<char>(std::tolower(ch));
            });
            return result;
        }

        bool ContainsCaseInsensitive(std::string_view haystack, std::string_view needle) {
            if (needle.empty()) {
                return true;
            }
            return ToLowerCopy(haystack).find(ToLowerCopy(needle)) != std::string::npos;
        }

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

        m_ContentCurrentDir = VFS::GetContentRoot();
        m_CurrentLevelPath = VFS::Resolve("content://Levels/Default.rlevel");

        if (std::filesystem::exists(m_CurrentLevelPath)) {
            OpenLevel(m_CurrentLevelPath);
        } else {
            CreateNewLevelAsset("Default", VFS::GetContentRoot() / "Levels");
        }

        engine.GetRuntimeUI().SetPlaying(false);
        m_IsPIEPlaying = false;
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

    void EditorLayer::CreateNewFolder(const std::string& folderName) {
        if (folderName.empty()) {
            return;
        }
        const auto baseDir = std::filesystem::exists(m_ContentCurrentDir) ? m_ContentCurrentDir : VFS::GetContentRoot();
        const auto newDir = baseDir / folderName;
        std::error_code ec;
        if (std::filesystem::create_directories(newDir, ec)) {
            RV_INFO("Created folder {}", VFS::ToVirtual(newDir));
            AssetManager::Refresh();
        } else if (ec) {
            RV_ERROR("Failed to create folder '{}': {}", folderName, ec.message());
        }
    }

    void EditorLayer::CreateNewLevelAsset(const std::string& levelName, const std::filesystem::path& targetDir) {
        if (!m_Engine || levelName.empty()) {
            return;
        }
        SyncPlayInEditorState(false);
        m_Engine->GetRuntimeUI().SetPlaying(false);

        auto& scene = m_Engine->GetActiveScene();
        auto& reg = scene.GetRegistry();
        reg.clear();

        auto cam = scene.CreateEntity("Main Camera");
        reg.get<TransformComponent>(cam).position = {0.0f, 2.8f, 6.2f};
        reg.get<TransformComponent>(cam).rotationEuler = {-16.0f, -90.0f, 0.0f};
        reg.emplace<CameraComponent>(cam);

        auto sun = scene.CreateEntity("Directional Light");
        reg.get<TransformComponent>(sun).rotationEuler = {25.0f, 35.0f, 0.0f};
        reg.emplace<LightComponent>(sun);

        auto stage = scene.CreateEntity("Stage Cube");
        reg.get<TransformComponent>(stage).position = {0.0f, 0.8f, 0.0f};
        reg.emplace<MeshComponent>(stage, MeshPreset::Cube, MeshType::Static, glm::vec4{0.25f, 0.60f, 0.95f, 1.0f});

        const auto folder = targetDir.empty()
            ? (std::filesystem::exists(m_ContentCurrentDir) ? m_ContentCurrentDir : VFS::GetContentRoot() / "Levels")
            : targetDir;
        m_CurrentLevelPath = folder / (levelName + ".rlevel");
        m_SelectedEntity = stage;
        SaveCurrentLevel();
    }

    void EditorLayer::OpenLevel(const std::filesystem::path& path) {
        if (!m_Engine) {
            return;
        }
        SyncPlayInEditorState(false);
        m_Engine->GetRuntimeUI().SetPlaying(false);

        if (auto res = SceneSerializer::LoadFromFile(m_Engine->GetActiveScene(), path); res) {
            m_CurrentLevelPath = path;
            m_SelectedEntity = entt::null;
            auto view = m_Engine->GetActiveScene().GetRegistry().view<MeshComponent>();
            if (view.begin() != view.end()) {
                m_SelectedEntity = *view.begin();
            }
        } else {
            RV_ERROR("Failed to open level: {}", res.error().message);
        }
    }

    void EditorLayer::SaveCurrentLevel() {
        if (!m_Engine || m_CurrentLevelPath.empty()) {
            return;
        }
        if (m_IsPIEPlaying) {
            RV_WARN("Stop Play-In-Editor before saving level");
            return;
        }
        if (auto res = SceneSerializer::SaveToFile(m_Engine->GetActiveScene(), m_CurrentLevelPath); !res) {
            RV_ERROR("Failed to save level: {}", res.error().message);
        } else {
            AssetManager::Refresh();
        }
    }

    void EditorLayer::SyncPlayInEditorState(bool wantPlay) {
        if (!m_Engine || wantPlay == m_IsPIEPlaying) {
            return;
        }

        auto& scene = m_Engine->GetActiveScene();
        if (wantPlay) {
            m_SceneBackupJson = SceneSerializer::SerializeToString(scene);
            m_IsPIEPlaying = true;
            m_Engine->BeginPlay(true);
            RV_INFO("Entered Play-In-Editor mode");
        } else {
            m_Engine->EndPlay();
            m_IsPIEPlaying = false;
            if (!m_SceneBackupJson.empty()) {
                SceneSerializer::DeserializeFromString(scene, m_SceneBackupJson);
                m_SceneBackupJson.clear();
                m_SelectedEntity = entt::null;
            }
            RV_INFO("Exited Play-In-Editor mode (scene restored)");
        }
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

        const float scrollY = input.GetScrollDelta().y;
        if (std::abs(scrollY) > 0.001f) {
            camTr->position += forward * (scrollY * 0.65f);
        }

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
        style.ChildRounding = 3.0f;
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
        // Split Right first so Details spans full height; dock Content Browser & Output Log together as tabs in dockBottom
        ImGuiID dockRight = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Right, 0.24f, nullptr, &dockMain);
        ImGuiID dockBottom = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Down, 0.27f, nullptr, &dockMain);
        ImGuiID dockLeft = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Left, 0.22f, nullptr, &dockMain);

        ImGui::DockBuilderDockWindow("Outliner", dockLeft);
        ImGui::DockBuilderDockWindow("Details", dockRight);
        ImGui::DockBuilderDockWindow("Content Browser", dockBottom);
        ImGui::DockBuilderDockWindow("Output Log", dockBottom);
        ImGui::DockBuilderDockWindow("Viewport", dockMain);

        ImGui::DockBuilderFinish(dockspaceId);
        m_FocusContentTabOnce = true;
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
        DrawContentBrowser();
        DrawOutputLog();
        DrawViewport();
        DrawModals();

        if (m_FocusContentTabOnce) {
            ImGui::SetWindowFocus("Content Browser");
            m_FocusContentTabOnce = false;
        }

        ImGui::Render();
        m_ImGuiDiligent->Render(context);
    }

    void EditorLayer::DrawMainMenuBar() {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 8.0f));
        if (ImGui::BeginMainMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("New Level...", "Ctrl+N")) {
                    m_OpenNewLevelModal = true;
                }
                if (ImGui::MenuItem("Reload Level", "Ctrl+O")) {
                    OpenLevel(m_CurrentLevelPath);
                }
                if (ImGui::MenuItem("Save Level", "Ctrl+S")) {
                    SaveCurrentLevel();
                }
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
                ImGui::MenuItem("Content Browser", nullptr, true);
                ImGui::MenuItem("Output Log", nullptr, true);
                ImGui::EndMenu();
            }

            char rightText[160]{};
            std::snprintf(rightText, sizeof(rightText), "Rvelent Engine  |  %s  |  %.*s",
                          m_CurrentLevelPath.filename().string().c_str(),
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

    void EditorLayer::DrawModals() {
        if (m_OpenNewLevelModal) {
            ImGui::OpenPopup("Create New Level");
            m_OpenNewLevelModal = false;
        }
        if (m_OpenNewFolderModal) {
            ImGui::OpenPopup("Create New Folder");
            m_OpenNewFolderModal = false;
        }

        if (ImGui::BeginPopupModal("Create New Level", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Create Level in: %s", VFS::ToVirtual(m_ContentCurrentDir).c_str());
            ImGui::SetNextItemWidth(300.0f);
            const bool enterPressed = ImGui::InputText("##NewLevelName", m_NewLevelName, sizeof(m_NewLevelName), ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::Spacing();

            if (ImGui::Button("Create", ImVec2(120.0f, 0.0f)) || enterPressed) {
                CreateNewLevelAsset(m_NewLevelName, m_ContentCurrentDir);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        if (ImGui::BeginPopupModal("Create New Folder", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Create Folder in: %s", VFS::ToVirtual(m_ContentCurrentDir).c_str());
            ImGui::SetNextItemWidth(300.0f);
            const bool enterPressed = ImGui::InputText("##NewFolderName", m_NewFolderName, sizeof(m_NewFolderName), ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::Spacing();

            if (ImGui::Button("Create", ImVec2(120.0f, 0.0f)) || enterPressed) {
                CreateNewFolder(m_NewFolderName);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

    void EditorLayer::DrawBottomStatusBar() {
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 4.0f));
        if (ImGui::BeginViewportSideBar("##BottomStatusBar", ImGui::GetMainViewport(), ImGuiDir_Down, 26.0f, flags)) {
            if (ImGui::BeginMenuBar()) {
                const auto entityCount = m_Engine->GetActiveScene().GetRegistry().storage<entt::entity>().size();
                ImGui::TextDisabled("%s   |   Entities: %zu   |   Layout: %s",
                                    m_IsPIEPlaying ? "Playing (PIE)" : "Editing",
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
            if (!ContainsCaseInsensitive(tag.tag, m_OutlinerFilter)) {
                continue;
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

    void EditorLayer::DrawContentFolderTree(const std::filesystem::path& dir) {
        std::error_code ec;
        std::vector<std::filesystem::path> subDirs;
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (entry.is_directory()) {
                subDirs.push_back(entry.path());
            }
        }
        std::sort(subDirs.begin(), subDirs.end());

        const std::string label = (dir == VFS::GetContentRoot()) ? "Content" : dir.filename().string();
        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (dir == VFS::GetContentRoot()) {
            flags |= ImGuiTreeNodeFlags_DefaultOpen;
        }
        if (subDirs.empty()) {
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
        }
        if (m_ContentCurrentDir == dir) {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        const bool opened = ImGui::TreeNodeEx(dir.string().c_str(), flags, "%s", label.c_str());
        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
            m_ContentCurrentDir = dir;
        }

        if (opened && !subDirs.empty()) {
            for (const auto& sub : subDirs) {
                DrawContentFolderTree(sub);
            }
            ImGui::TreePop();
        }
    }

    void EditorLayer::DrawContentBrowser() {
        ImGui::Begin("Content Browser");

        const auto& contentRoot = VFS::GetContentRoot();
        if (m_ContentCurrentDir.empty() || !std::filesystem::exists(m_ContentCurrentDir)) {
            m_ContentCurrentDir = contentRoot;
        }

        // Top Unreal-style generic Content Browser bar
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.44f, 0.24f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.14f, 0.56f, 0.32f, 1.0f));
        if (ImGui::Button("+ Add")) {
            ImGui::OpenPopup("ContentAddPopup");
        }
        ImGui::PopStyleColor(2);

        if (ImGui::BeginPopup("ContentAddPopup")) {
            if (ImGui::MenuItem("New Folder...")) {
                m_OpenNewFolderModal = true;
            }
            if (ImGui::MenuItem("Level Asset (.rlevel)...")) {
                m_OpenNewLevelModal = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Rescan Content")) {
                AssetManager::Refresh();
            }
            ImGui::EndPopup();
        }

        ImGui::SameLine();
        if (ImGui::Button("Save All")) {
            SaveCurrentLevel();
        }

        ImGui::SameLine();
        const bool atRoot = (m_ContentCurrentDir == contentRoot);
        if (atRoot) ImGui::BeginDisabled();
        if (ImGui::Button("Up")) {
            m_ContentCurrentDir = m_ContentCurrentDir.parent_path();
        }
        if (atRoot) ImGui::EndDisabled();

        ImGui::SameLine();
        // Clickable breadcrumbs for current virtual directory
        {
            std::filesystem::path rel = std::filesystem::relative(m_ContentCurrentDir, contentRoot);
            if (ImGui::Button("Content")) {
                m_ContentCurrentDir = contentRoot;
            }
            if (rel != ".") {
                std::filesystem::path accum = contentRoot;
                for (const auto& part : rel) {
                    accum /= part;
                    ImGui::SameLine(0.0f, 3.0f);
                    ImGui::TextDisabled(">");
                    ImGui::SameLine(0.0f, 3.0f);
                    if (ImGui::Button(part.string().c_str())) {
                        m_ContentCurrentDir = accum;
                    }
                }
            }
        }

        ImGui::SameLine();
        const float filterAreaW = 285.0f;
        const float rightX = ImGui::GetWindowContentRegionMax().x - filterAreaW;
        if (rightX > ImGui::GetCursorPosX() + 12.0f) {
            ImGui::SetCursorPosX(rightX);
        }
        ImGui::SetNextItemWidth(165.0f);
        ImGui::InputTextWithHint("##ContentSearch", "Search Content...", m_ContentFilter, sizeof(m_ContentFilter));
        ImGui::SameLine();
        const char* typeLabels[] = {"All", "Level", "Mesh", "Texture", "Shader"};
        ImGui::SetNextItemWidth(110.0f);
        ImGui::Combo("##ContentType", &m_ContentTypeFilter, typeLabels, IM_ARRAYSIZE(typeLabels));

        ImGui::Separator();

        // Split: Left folder tree + Right asset tile grid
        if (ImGui::BeginTable("ContentSplit", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
            ImGui::TableSetupColumn("Folders", ImGuiTableColumnFlags_WidthFixed, 200.0f);
            ImGui::TableSetupColumn("Assets", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);
            ImGui::BeginChild("ContentFolderTree", ImVec2(0.0f, 0.0f));
            DrawContentFolderTree(contentRoot);
            ImGui::EndChild();

            ImGui::TableSetColumnIndex(1);
            ImGui::BeginChild("ContentAssetGrid", ImVec2(0.0f, 0.0f));

            if (ImGui::BeginPopupContextWindow("ContentEmptyContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
                if (ImGui::MenuItem("New Folder...")) {
                    m_OpenNewFolderModal = true;
                }
                if (ImGui::MenuItem("New Level Asset...")) {
                    m_OpenNewLevelModal = true;
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Refresh")) {
                    AssetManager::Refresh();
                }
                ImGui::EndPopup();
            }

            std::error_code ec;
            std::vector<std::filesystem::directory_entry> dirs;
            std::vector<std::filesystem::directory_entry> files;
            for (const auto& entry : std::filesystem::directory_iterator(m_ContentCurrentDir, ec)) {
                if (!ContainsCaseInsensitive(entry.path().filename().string(), m_ContentFilter)) {
                    continue;
                }
                if (entry.is_directory()) {
                    if (m_ContentTypeFilter == 0) {
                        dirs.push_back(entry);
                    }
                } else if (entry.is_regular_file()) {
                    const AssetType t = AssetManager::ClassifyExtension(entry.path());
                    if (m_ContentTypeFilter == 0 ||
                        (m_ContentTypeFilter == 1 && t == AssetType::Level) ||
                        (m_ContentTypeFilter == 2 && t == AssetType::Mesh) ||
                        (m_ContentTypeFilter == 3 && t == AssetType::Texture) ||
                        (m_ContentTypeFilter == 4 && t == AssetType::Shader)) {
                        files.push_back(entry);
                    }
                }
            }

            constexpr float kTileW = 104.0f;
            constexpr float kTileH = 82.0f;
            const float availW = ImGui::GetContentRegionAvail().x;
            const float cellSpan = kTileW + 10.0f;
            const int cols = std::max(1, static_cast<int>(availW / cellSpan));
            int colIdx = 0;

            auto drawTile = [&](const std::filesystem::path& path, bool isDir, const char* kindTag, ImU32 stripCol) {
                if (colIdx > 0) {
                    ImGui::SameLine(0.0f, 10.0f);
                }

                const std::string name = isDir ? path.filename().string() : path.stem().string();
                const bool isSelected = (path == m_SelectedAssetPath) || (!isDir && path == m_CurrentLevelPath);

                ImGui::PushID(path.string().c_str());
                const ImVec2 pos = ImGui::GetCursorScreenPos();
                if (ImGui::InvisibleButton("##Tile", ImVec2(kTileW, kTileH))) {
                    m_SelectedAssetPath = path;
                }
                const bool hovered = ImGui::IsItemHovered();
                if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    if (isDir) {
                        m_ContentCurrentDir = path;
                    } else if (AssetManager::ClassifyExtension(path) == AssetType::Level) {
                        OpenLevel(path);
                    }
                }

                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImVec2 pMax(pos.x + kTileW, pos.y + kTileH);
                const ImU32 bgCol = isSelected ? IM_COL32(36, 62, 96, 255)
                                  : (hovered ? IM_COL32(44, 48, 56, 255) : IM_COL32(31, 33, 38, 255));
                const ImU32 borderCol = isSelected ? IM_COL32(46, 146, 248, 255) : IM_COL32(55, 58, 66, 255);
                dl->AddRectFilled(pos, pMax, bgCol, 4.0f);
                dl->AddRectFilled(pos, ImVec2(pMax.x, pos.y + 4.0f), stripCol, 4.0f, ImDrawFlags_RoundCornersTop);
                dl->AddRect(pos, pMax, borderCol, 4.0f);

                dl->AddText(ImVec2(pos.x + 8.0f, pos.y + 12.0f), stripCol, kindTag);
                dl->PushClipRect(ImVec2(pos.x + 6.0f, pos.y + 34.0f), ImVec2(pMax.x - 6.0f, pMax.y - 6.0f), true);
                dl->AddText(nullptr, 0.0f, ImVec2(pos.x + 8.0f, pos.y + 36.0f), IM_COL32(230, 234, 240, 255), name.c_str(), nullptr, kTileW - 14.0f);
                dl->PopClipRect();

                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("%s", VFS::ToVirtual(path).c_str());
                }

                ImGui::PopID();
                colIdx = (colIdx + 1) % cols;
            };

            for (const auto& d : dirs) {
                drawTile(d.path(), true, "Folder", IM_COL32(226, 178, 72, 255));
            }
            for (const auto& f : files) {
                const AssetType type = AssetManager::ClassifyExtension(f.path());
                const char* tag = "Asset";
                ImU32 col = IM_COL32(150, 160, 175, 255);
                if (type == AssetType::Level) {
                    tag = "Level";
                    col = IM_COL32(56, 162, 250, 255);
                } else if (type == AssetType::Mesh) {
                    tag = "StaticMesh";
                    col = IM_COL32(72, 198, 162, 255);
                } else if (type == AssetType::Texture) {
                    tag = "Texture";
                    col = IM_COL32(224, 98, 92, 255);
                } else if (type == AssetType::Shader) {
                    tag = "Shader";
                    col = IM_COL32(178, 118, 232, 255);
                }
                drawTile(f.path(), false, tag, col);
            }

            ImGui::EndChild();
            ImGui::EndTable();
        }

        ImGui::End();
    }

    void EditorLayer::DrawOutputLog() {
        ImGui::Begin("Output Log");

        if (ImGui::Button("Clear")) {
            Log::ClearEntries();
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(240.0f);
        ImGui::InputTextWithHint("##LogFilter", "Filter log...", m_LogFilter, sizeof(m_LogFilter));
        ImGui::SameLine();
        ImGui::TextDisabled("Active Level: %s  |  Indexed Assets: %zu",
                            VFS::ToVirtual(m_CurrentLevelPath).c_str(),
                            AssetManager::GetAllAssets().size());
        ImGui::Separator();

        ImGui::BeginChild("OutputLogScroll", ImVec2(0.0f, 0.0f), false, ImGuiWindowFlags_HorizontalScrollbar);
        const auto entries = Log::GetEntriesSnapshot();
        for (const auto& entry : entries) {
            if (!ContainsCaseInsensitive(entry.message, m_LogFilter)) {
                continue;
            }
            ImVec4 color(0.84f, 0.87f, 0.91f, 1.0f);
            if (entry.level == spdlog::level::warn) {
                color = ImVec4(0.95f, 0.78f, 0.30f, 1.0f);
            } else if (entry.level >= spdlog::level::err) {
                color = ImVec4(0.96f, 0.42f, 0.42f, 1.0f);
            } else if (entry.level == spdlog::level::trace) {
                color = ImVec4(0.60f, 0.64f, 0.70f, 1.0f);
            }
            ImGui::PushStyleColor(ImGuiCol_Text, color);
            ImGui::TextUnformatted(entry.message.c_str());
            ImGui::PopStyleColor();
        }
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 8.0f) {
            ImGui::SetScrollHereY(1.0f);
        }
        ImGui::EndChild();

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

            auto& ui = m_Engine->GetRuntimeUI();
            const auto rects = ui.EvaluateOverlay(
                barAvail.x, barAvail.y, localMouseX, localMouseY, mouseClicked, ImGui::GetIO().Framerate);

            const auto tbState = ui.GetToolbarState();
            SyncPlayInEditorState(tbState.isPlaying);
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
