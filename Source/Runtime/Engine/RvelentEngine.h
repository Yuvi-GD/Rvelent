#pragma once

#include <vector>

#include "Runtime/Core/Events.h"
#include "Runtime/Core/Types.h"
#include "Runtime/Engine/Layer.h"
#include "Runtime/Interfaces/IAudioSystem.h"
#include "Runtime/Interfaces/IInputSystem.h"
#include "Runtime/Interfaces/IPhysicsSystem.h"
#include "Runtime/Interfaces/IRenderer.h"
#include "Runtime/Interfaces/IWindow.h"
#include "Runtime/Scene/Scene.h"

namespace Rvelent {

    class RvelentEngine {
    public:
        RvelentEngine();
        ~RvelentEngine();

        Result<void> Initialize(const WindowProps& windowProps = {});
        void Run();
        void Shutdown();

        void PushLayer(Scope<Layer> layer);

        IWindow& GetWindow() { return *m_Window; }
        IInputSystem& GetInput() { return *m_Input; }
        IRenderer& GetRenderer() { return *m_Renderer; }
        Scene& GetActiveScene() { return *m_ActiveScene; }
        EventBus& GetEventBus() { return m_EventBus; }

    private:
        Scope<IWindow> m_Window;
        Scope<IInputSystem> m_Input;
        Scope<IRenderer> m_Renderer;
        Scope<IPhysicsSystem> m_Physics;
        Scope<IAudioSystem> m_Audio;
        Scope<Scene> m_ActiveScene;
        EventBus m_EventBus;
        std::vector<Scope<Layer>> m_Layers;

        bool m_Initialized = false;
        bool m_Running = false;
    };

}
