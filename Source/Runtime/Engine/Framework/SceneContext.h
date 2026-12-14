#pragma once

namespace Rvelent {

    class Scene;
    class EventBus;
    class IInputSystem;
    class IUISystem;

    /**
     * @brief Non-owning runtime context passed to scene controllers and systems.
     */
    struct SceneContext {
        Scene* scene = nullptr;
        EventBus* events = nullptr;
        IInputSystem* input = nullptr;
        IUISystem* ui = nullptr;
        bool isPIE = false;

        bool IsValid() const {
            return scene != nullptr && events != nullptr && input != nullptr;
        }
    };

}
