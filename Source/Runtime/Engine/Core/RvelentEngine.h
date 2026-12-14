#pragma once

#include <filesystem>
#include <vector>

#include "Runtime/Core/Events/Events.h"
#include "Runtime/Core/Types.h"
#include "Runtime/Engine/Core/Layer.h"
#include "Runtime/Engine/Framework/GameManager.h"
#include "Runtime/Engine/Framework/SceneContext.h"
#include "Runtime/Engine/Scene/Scene.h"
#include "Runtime/Interfaces/Audio/IAudioSystem.h"
#include "Runtime/Interfaces/Animation/IAnimationSystem.h"
#include "Runtime/Interfaces/Navigation/INavigationSystem.h"
#include "Runtime/Interfaces/Physics/IPhysicsSystem.h"
#include "Runtime/Interfaces/Platform/IInputSystem.h"
#include "Runtime/Interfaces/Platform/IWindow.h"
#include "Runtime/Interfaces/Profiling/IProfiler.h"
#include "Runtime/Interfaces/Render/IRenderer.h"
#include "Runtime/Interfaces/Threading/IJobSystem.h"
#include "Runtime/Interfaces/UI/IUISystem.h"

namespace Rvelent {

    class RvelentEngine {
    public:
        RvelentEngine();
        ~RvelentEngine();

        Result<void> Initialize(const WindowProps& windowProps = {});
        void Run();
        void Shutdown();

        Result<void> OpenProject(const std::filesystem::path& rprojPath);

        void PushLayer(Scope<Layer> layer);

        void BeginPlay(bool isPIE);
        void EndPlay();

        IWindow& GetWindow() { return *m_Window; }
        IInputSystem& GetInput() { return *m_Input; }
        IRenderer& GetRenderer() { return *m_Renderer; }
        IUISystem& GetRuntimeUI() { return *m_RuntimeUI; }
        IJobSystem& GetJobSystem() { return *m_JobSystem; }
        IProfiler* GetProfiler() const { return m_Profiler.get(); }
        Scene& GetActiveScene() { return *m_ActiveScene; }
        EventBus& GetEventBus() { return m_EventBus; }
        GameManager& GetGameManager() { return *m_GameManager; }

    private:
        void RenderFrame();
        SceneContext MakeSceneContext(bool isPIE);

        Scope<IWindow> m_Window;
        Scope<IInputSystem> m_Input;
        Scope<IRenderer> m_Renderer;
        Scope<IUISystem> m_RuntimeUI;
        Scope<IJobSystem> m_JobSystem;
        Scope<IPhysicsSystem> m_Physics;
        Scope<IAudioSystem> m_Audio;
        Scope<IAnimationSystem> m_Animation;
        Scope<INavigationSystem> m_Navigation;
        Scope<IProfiler> m_Profiler;
        Scope<Scene> m_ActiveScene;
        Scope<GameManager> m_GameManager;
        EventBus m_EventBus;
        std::vector<Scope<Layer>> m_Layers;

        bool m_Initialized = false;
        bool m_Running = false;
        bool m_IsRenderingFrame = false;
        bool m_IsPIE = false;
    };

}
