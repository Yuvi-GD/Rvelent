#include "Kernel/KernelHost/RvelentEngine.h"

#include <chrono>
#include <thread>
#include "Kernel/Diagnostics/CrashGuard.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"

namespace Rvelent {

    RvelentEngine::RvelentEngine() = default;

    RvelentEngine::~RvelentEngine() {
        if (m_Initialized) {
            Shutdown();
        }
    }

    bool RvelentEngine::IsShippingBuild() const {
#if defined(RVELENT_SHIPPING) && RVELENT_SHIPPING
        return true;
#else
        return false;
#endif
    }

    void RvelentEngine::SetExecutablePath(const std::filesystem::path& exePath) {
        if (!exePath.empty()) {
            std::error_code ec;
            const auto canon = std::filesystem::weakly_canonical(exePath, ec);
            m_ExecutablePath = (!ec && !canon.empty()) ? canon : exePath;
            m_Addons.SetExecutableDir(m_ExecutablePath.parent_path());
        }
    }

    void RvelentEngine::RegisterModule(Scope<IModule> module) {
        m_Addons.RegisterModule(std::move(module));
    }

    void RvelentEngine::SetBuiltinAddonRegistrar(BuiltinAddonRegistrar fn) {
        m_BuiltinRegistrar = std::move(fn);
    }

    void RvelentEngine::SetRenderViewBuilder(RenderViewBuilder fn) {
        m_RenderViewBuilder = std::move(fn);
    }

    void RvelentEngine::SetSimulationActivePredicate(SimulationActiveFn fn) {
        m_IsSimulationActive = std::move(fn);
    }

    Result<void> RvelentEngine::Initialize(const WindowProps& windowProps, bool editorMode) {
        BootSpec spec;
        spec.role = editorMode ? WorkspaceRole::Editor : WorkspaceRole::Game;
        spec.windowProps = windowProps;
        spec.requireWindow = true;
        spec.requireRenderer = true;
        spec.allowExternalAddons = !IsShippingBuild();
        return Initialize(spec);
    }

    Result<void> RvelentEngine::Initialize(const BootSpec& spec) {
        m_BootSpec = spec;
        m_BootWindowProps = spec.windowProps;
        m_EditorMode = (spec.role == WorkspaceRole::Editor);

        const char* roleName =
            spec.role == WorkspaceRole::Headless ? "Headless" :
            spec.role == WorkspaceRole::App      ? "App" :
            spec.role == WorkspaceRole::Editor   ? "Editor" : "Game";

        Log::Init();
        CrashGuard::BeginBoot(roleName);
        if (const std::string quarantined = CrashGuard::ConsumePreviousCrashedAddon(); !quarantined.empty()) {
            RV_CORE_WARN("Previous boot crashed while loading add-on '{}'; quarantining for this session", quarantined);
            m_Addons.SetQuarantinedAddon(quarantined);
        }

        RV_CORE_INFO("Initializing Rvelent Kernel ({} / {} mode)...",
                     roleName,
                     IsShippingBuild() ? "Shipping" : "Dev");
        VFS::Initialize();
        m_BootStage = BootStage::CoreReady;
        m_BootStage = BootStage::ConfigReady;

        if (!m_BootSpec.stackProfile.empty()) {
            std::filesystem::path stackPath(m_BootSpec.stackProfile);
            if (!stackPath.has_extension() || !std::filesystem::exists(stackPath)) {
                const std::string stackName = stackPath.has_extension()
                    ? stackPath.stem().string()
                    : stackPath.filename().string();
                stackPath = VFS::GetEngineRoot() / "Config" / "Stacks" / (stackName + ".json");
            }
            if (auto stackRes = BootProfileIO::ApplyStackProfile(m_BootSpec, stackPath); !stackRes) {
                return std::unexpected(stackRes.error());
            }
            RV_CORE_INFO("Active stack profile '{}' ({} allowed, {} required add-ons)",
                         m_BootSpec.stackProfile, m_BootSpec.allowedAddons.size(), m_BootSpec.requiredAddons.size());
        }
        m_Addons.SetStackAllowlist(m_BootSpec.allowedAddons);

        if (m_BuiltinRegistrar) {
            m_BuiltinRegistrar(m_Addons);
        }
        if (m_BootSpec.allowExternalAddons) {
            m_Addons.DiscoverAndLoadInterfaces(*this);
            m_Addons.DiscoverAndPrepareEngineModules(*this);
        }
        m_BootStage = BootStage::ModulesLoaded;

        if (auto modRes = m_Addons.StartupAll(*this); !modRes) {
            return std::unexpected(modRes.error());
        }

        if (m_BootSpec.allowExternalAddons) {
            m_Addons.DiscoverAndLoadEngineAddons(*this, m_EditorMode);
        }

        for (const auto& reqAddon : m_BootSpec.requiredAddons) {
            if (!m_Addons.HasAddonId(reqAddon)) {
                return std::unexpected(Error{"BootSpec missing required add-on '" + reqAddon + "'"});
            }
        }

        auto* window = m_Services.TryGet<IWindow>();
        if (m_BootSpec.requireWindow && (!window || !window->GetNativeHandle())) {
            return std::unexpected(Error{"No valid IWindow service registered by platform module"});
        }

        auto* renderer = m_Services.TryGet<IRenderer>();
        if (m_BootSpec.requireRenderer && !renderer) {
            return std::unexpected(Error{"No IRenderer service registered by render module"});
        }

        m_BootStage = BootStage::ServicesReady;

        if (renderer) {
            renderer->SetUIOverlayCallback([this]() {
                for (const auto& layer : m_Layers) {
                    layer->OnUIRender();
                }
            });
        }

        if (window) {
            window->SetLiveResizeCallback([this](uint32_t width, uint32_t height) {
                auto* r = m_Services.TryGet<IRenderer>();
                if (!m_Initialized || !m_Running || m_IsRenderingFrame || !r) {
                    return;
                }
                r->Resize(width, height);
                RenderFrame();
            });
        }

        m_BootStage = BootStage::AssetsReady;
        m_Initialized = true;
        CrashGuard::MarkBootSucceeded();
        RV_CORE_INFO("Rvelent Kernel initialized ({} modules, renderer '{}')",
                     m_Addons.GetLoadedDescriptors().size(),
                     renderer ? renderer->GetBackendName() : "Headless");
        return {};
    }

    void RvelentEngine::RequestExit() {
        m_Running = false;
        if (auto* window = m_Services.TryGet<IWindow>()) {
            window->RequestClose();
        }
    }

    void RvelentEngine::PushLayer(Scope<Layer> layer) {
        if (!layer) {
            return;
        }
        layer->OnAttach(*this);
        m_Layers.push_back(std::move(layer));
    }

    void RvelentEngine::RenderFrame() {
        auto* renderer = m_Services.TryGet<IRenderer>();
        if (m_IsRenderingFrame || !renderer) {
            return;
        }
        m_IsRenderingFrame = true;
        m_Scheduler.DispatchStage(UpdateStage::PreRender, 0.0f);

        RenderSceneView sceneView;
        if (m_RenderViewBuilder) {
            m_RenderViewBuilder(sceneView);
        }

        renderer->BeginFrame();
        renderer->RenderScene(sceneView);
        m_Scheduler.DispatchStage(UpdateStage::Render, 0.0f);
        for (const auto& layer : m_Layers) {
            layer->OnRender();
        }
        renderer->EndFrame();
        m_Scheduler.DispatchStage(UpdateStage::PostRender, 0.0f);
        m_IsRenderingFrame = false;
    }

    void RvelentEngine::Run() {
        if (!m_Initialized) {
            RV_CORE_ERROR("Cannot run RvelentEngine before Initialize()");
            return;
        }

        auto* window = m_Services.TryGet<IWindow>();
        if (!window && m_BootSpec.requireWindow) {
            return;
        }

        m_BootStage = BootStage::Running;
        m_Running = true;
        auto lastTime = std::chrono::steady_clock::now();

        while (m_Running && (!window || !window->IsCloseRequested())) {
            const auto now = std::chrono::steady_clock::now();
            const float dt = std::chrono::duration<float>(now - lastTime).count();
            lastTime = now;

            m_Scheduler.DispatchStage(UpdateStage::FrameStart, dt);

            auto* input = m_Services.TryGet<IInputSystem>();
            if (input) {
                input->BeginFrame();
            }

            if (window) {
                window->PollEvents([this, input](const void* nativeEvent) {
                    if (input) {
                        input->ProcessNativeEvent(nativeEvent, m_EventBus);
                    }
                    for (const auto& layer : m_Layers) {
                        layer->OnRawEvent(nativeEvent);
                    }
                });
            }

            m_Scheduler.DispatchStage(UpdateStage::Input, dt);
            m_EventBus.Dispatch();

            if (window && window->WasResized()) {
                if (auto* renderer = m_Services.TryGet<IRenderer>()) {
                    renderer->Resize(window->GetWidth(), window->GetHeight());
                }
                window->ClearResizedFlag();
            }

            const bool isSimulating = m_IsSimulationActive ? m_IsSimulationActive() : false;
            if (isSimulating) {
                m_Scheduler.DispatchStage(UpdateStage::FixedSimulation, dt);
            } else {
                m_Scheduler.DispatchStage(UpdateStage::Paused, dt);
            }

            m_Scheduler.DispatchStage(UpdateStage::Update, dt);
            for (const auto& layer : m_Layers) {
                layer->OnUpdate(dt);
            }

            if (m_Services.TryGet<IRenderer>()) {
                RenderFrame();
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(16));
            }
            m_Scheduler.DispatchStage(UpdateStage::FrameEnd, dt);
        }
    }

    void RvelentEngine::Shutdown() {
        if (!m_Initialized) {
            return;
        }

        m_BootStage = BootStage::ShuttingDown;
        m_Running = false;

        for (auto it = m_Layers.rbegin(); it != m_Layers.rend(); ++it) {
            (*it)->OnDetach();
        }
        m_Layers.clear();

        m_Scheduler.Clear();
        m_Addons.ShutdownAll(*this);
        m_Services.Clear();
        Log::Shutdown();

        m_Initialized = false;
    }

}
