#include "Runtime/Engine/RvelentEngine.h"

#include <chrono>
#include "Runtime/Core/Log.h"
#include "Runtime/Scene/SceneSystem.h"
#include "Runtime/UI/TetherHost.h"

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
        TetherHost::Initialize();

        m_Renderer->SetUIOverlayCallback([this]() {
            for (const auto& layer : m_Layers) {
                layer->OnUIRender();
            }
        });

        m_Initialized = true;
        RV_CORE_INFO("Rvelent Engine initialized with '{}' backend", m_Renderer->GetBackendName());
        return {};
    }

    void RvelentEngine::PushLayer(Scope<Layer> layer) {
        if (!layer) {
            return;
        }
        layer->OnAttach(*this);
        m_Layers.push_back(std::move(layer));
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

            const auto tbState = TetherHost::GetToolbarState();
            SceneSystem::Update(*m_ActiveScene, dt, tbState.isPlaying);

            if (m_Physics) {
                m_Physics->Step(*m_ActiveScene, dt);
            }
            if (m_Audio) {
                m_Audio->Update();
            }

            for (const auto& layer : m_Layers) {
                layer->OnUpdate(dt);
            }

            m_Renderer->BeginFrame();
            m_Renderer->RenderScene(*m_ActiveScene);
            for (const auto& layer : m_Layers) {
                layer->OnRender();
            }
            m_Renderer->EndFrame();
        }
    }

    void RvelentEngine::Shutdown() {
        if (!m_Initialized) {
            return;
        }

        m_Running = false;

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

        m_ActiveScene.reset();
        TetherHost::Shutdown();
        m_Input.reset();
        m_Window.reset();

        RV_CORE_INFO("Rvelent Engine shutdown complete");
        Log::Shutdown();
        m_Initialized = false;
    }

}
