#pragma once

#include <vector>

#include "Runtime/Core/Events/Events.h"
#include "Runtime/Core/Types.h"
#include "Runtime/Engine/Core/Layer.h"
#include "Runtime/Engine/Framework/GameInstance.h"
#include "Runtime/Engine/Framework/WorldContext.h"
#include "Runtime/Engine/Scene/Scene.h"
#include "Runtime/Interfaces/Audio/IAudioSystem.h"
#include "Runtime/Interfaces/Physics/IPhysicsSystem.h"
#include "Runtime/Interfaces/Platform/IInputSystem.h"
#include "Runtime/Interfaces/Platform/IWindow.h"
#include "Runtime/Interfaces/Render/IRenderer.h"
#include "Runtime/Interfaces/UI/IUISystem.h"

namespace Rvelent {

    class RvelentEngine {
    public:
        RvelentEngine();
        ~RvelentEngine();

        Result<void> Initialize(const WindowProps& windowProps = {});
        void Run();
        void Shutdown();

        void PushLayer(Scope<Layer> layer);

        void BeginPlay(bool isEditorPIE);
        void EndPlay();

        IWindow& GetWindow() { return *m_Window; }
        IInputSystem& GetInput() { return *m_Input; }
        IRenderer& GetRenderer() { return *m_Renderer; }
        IUISystem& GetRuntimeUI() { return *m_RuntimeUI; }
        Scene& GetActiveScene() { return *m_ActiveScene; }
        EventBus& GetEventBus() { return m_EventBus; }
        GameInstance& GetGameInstance() { return *m_GameInstance; }

    private:
        void RenderFrame();
        WorldContext MakeWorldContext(bool isEditorPIE);

        Scope<IWindow> m_Window;
        Scope<IInputSystem> m_Input;
        Scope<IRenderer> m_Renderer;
        Scope<IUISystem> m_RuntimeUI;
        Scope<IPhysicsSystem> m_Physics;
        Scope<IAudioSystem> m_Audio;
        Scope<Scene> m_ActiveScene;
        Scope<GameInstance> m_GameInstance;
        EventBus m_EventBus;
        std::vector<Scope<Layer>> m_Layers;

        bool m_Initialized = false;
        bool m_Running = false;
        bool m_IsRenderingFrame = false;
        bool m_IsPIE = false;
    };

}
