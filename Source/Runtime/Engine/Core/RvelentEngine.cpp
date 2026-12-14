#include "Runtime/Engine/Core/RvelentEngine.h"

#include <chrono>
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Assets/AssetManager.h"
#include "Runtime/Engine/Project/Project.h"
#include "Runtime/Engine/Scene/SceneSystem.h"

namespace Rvelent {

    RvelentEngine::RvelentEngine() = default;

    RvelentEngine::~RvelentEngine() {
        if (m_Initialized) {
            Shutdown();
        }
    }

    Result<void> RvelentEngine::Initialize(const WindowProps& windowProps) {
        Log::Init();
        RV_CORE_INFO("Initializing Rvelent Engine...");
        VFS::Initialize();
        AssetManager::Refresh();

        m_JobSystem = IJobSystem::CreateDefault();
        if (m_JobSystem) {
            if (auto jobRes = m_JobSystem->Initialize(); !jobRes) {
                RV_CORE_WARN("JobSystem init warning: {}", jobRes.error().message);
            }
        }

        m_Window = IWindow::Create(windowProps);
        if (!m_Window || !m_Window->GetNativeHandle()) {
            return std::unexpected(Error{"Failed to create platform window"});
        }

        m_Input = IInputSystem::Create();

        m_Renderer = IRenderer::CreateDefault();
        if (!m_Renderer) {
            return std::unexpected(Error{"No default renderer backend configured"});
        }

        const RenderInitParams renderParams{
            .nativeWindowHandle = m_Window->GetNativeHandle(),
            .width = m_Window->GetWidth(),
            .height = m_Window->GetHeight(),
            .vsync = m_Window->IsVSync(),
        };

        if (auto res = m_Renderer->Initialize(renderParams); !res) {
            return std::unexpected(res.error());
        }

        m_ActiveScene = CreateScope<Scene>();
        m_GameManager = CreateScope<GameManager>();

        m_RuntimeUI = IUISystem::CreateDefault();
        if (m_RuntimeUI) {
            m_RuntimeUI->Initialize();
        }

        m_Renderer->SetUIOverlayCallback([this]() {
            for (const auto& layer : m_Layers) {
                layer->OnUIRender();
            }
        });

        // Live-render while user drags window border on Windows modal resize loop
        m_Window->SetLiveResizeCallback([this](uint32_t width, uint32_t height) {
            if (!m_Initialized || !m_Running || m_IsRenderingFrame) {
                return;
            }
            m_Renderer->Resize(width, height);
            RenderFrame();
        });

        m_Initialized = true;
        RV_CORE_INFO("Rvelent Engine initialized with '{}' backend", m_Renderer->GetBackendName());
        return {};
    }

    Result<void> RvelentEngine::OpenProject(const std::filesystem::path& rprojPath) {
        auto res = ProjectManager::LoadProject(rprojPath);
        if (!res) {
            return std::unexpected(res.error());
        }
        return {};
    }

    void RvelentEngine::PushLayer(Scope<Layer> layer) {
        if (!layer) {
            return;
        }
        layer->OnAttach(*this);
        m_Layers.push_back(std::move(layer));
    }

    SceneContext RvelentEngine::MakeSceneContext(bool isPIE) {
        return SceneContext{
            .scene = m_ActiveScene.get(),
            .events = &m_EventBus,
            .input = m_Input.get(),
            .ui = m_RuntimeUI.get(),
            .isPIE = isPIE,
        };
    }

    void RvelentEngine::BeginPlay(bool isPIE) {
        if (!m_GameManager) {
            return;
        }
        m_IsPIE = isPIE;
        auto ctx = MakeSceneContext(m_IsPIE);
        m_GameManager->BeginPlay(ctx);
    }

    void RvelentEngine::EndPlay() {
        if (!m_GameManager) {
            return;
        }
        auto ctx = MakeSceneContext(m_IsPIE);
        m_GameManager->EndPlay(ctx);
        m_IsPIE = false;
    }

    void RvelentEngine::RenderFrame() {
        if (m_IsRenderingFrame || !m_Renderer || !m_ActiveScene) {
            return;
        }
        m_IsRenderingFrame = true;
        SceneSystem::UpdateWorldTransforms(*m_ActiveScene);
        m_Renderer->BeginFrame();
        m_Renderer->RenderScene(*m_ActiveScene);
        for (const auto& layer : m_Layers) {
            layer->OnRender();
        }
        m_Renderer->EndFrame();
        m_IsRenderingFrame = false;
    }

    void RvelentEngine::Run() {
        if (!m_Initialized) {
            RV_CORE_ERROR("Cannot run RvelentEngine before Initialize()");
            return;
        }

        m_Running = true;
        auto lastTime = std::chrono::steady_clock::now();

        while (m_Running && !m_Window->IsCloseRequested()) {
            const auto now = std::chrono::steady_clock::now();
            const float dt = std::chrono::duration<float>(now - lastTime).count();
            lastTime = now;

            m_Input->BeginFrame();

            m_Window->PollEvents([this](const void* nativeEvent) {
                m_Input->ProcessNativeEvent(nativeEvent, m_EventBus);
                for (const auto& layer : m_Layers) {
                    layer->OnRawEvent(nativeEvent);
                }
            });

            m_EventBus.Dispatch();

            if (m_Window->WasResized()) {
                m_Renderer->Resize(m_Window->GetWidth(), m_Window->GetHeight());
                m_Window->ClearResizedFlag();
            }

            const bool isPlaying = m_GameManager && m_GameManager->IsPlaying();
            SceneSystem::Update(*m_ActiveScene, dt, isPlaying);

            if (isPlaying) {
                auto ctx = MakeSceneContext(m_IsPIE);
                m_GameManager->Tick(ctx, dt);
            }

            if (m_Physics) {
                m_Physics->Step(*m_ActiveScene, dt);
            }
            if (m_Audio) {
                m_Audio->Update();
            }

            for (const auto& layer : m_Layers) {
                layer->OnUpdate(dt);
            }

            RenderFrame();
        }
    }

    void RvelentEngine::Shutdown() {
        if (!m_Initialized) {
            return;
        }

        m_Running = false;

        if (m_GameManager && m_GameManager->IsPlaying()) {
            EndPlay();
        }

        for (auto it = m_Layers.rbegin(); it != m_Layers.rend(); ++it) {
            (*it)->OnDetach();
        }
        m_Layers.clear();

        if (m_Physics) {
            m_Physics->Shutdown();
            m_Physics.reset();
        }
        if (m_Audio) {
            m_Audio->Shutdown();
            m_Audio.reset();
        }
        if (m_Renderer) {
            m_Renderer->Shutdown();
            m_Renderer.reset();
        }
        if (m_RuntimeUI) {
            m_RuntimeUI->Shutdown();
            m_RuntimeUI.reset();
        }
        if (m_JobSystem) {
            m_JobSystem->Shutdown();
            m_JobSystem.reset();
        }

        m_GameManager.reset();
        m_ActiveScene.reset();
        m_Input.reset();
        m_Window.reset();

        RV_CORE_INFO("Rvelent Engine shutdown complete");
        Log::Shutdown();
        m_Initialized = false;
    }

}
