#pragma once

namespace Rvelent {

    class Scene;
    class EventBus;
    class IInputSystem;
    class IUISystem;

    /**
     * @brief Non-owning gameplay runtime context passed to GameModes and systems.
     */
    struct WorldContext {
        Scene* scene = nullptr;
        EventBus* events = nullptr;
        IInputSystem* input = nullptr;
        IUISystem* ui = nullptr;
        bool isEditorPIE = false;

        bool IsValid() const {
            return scene != nullptr && events != nullptr && input != nullptr;
        }
    };

}
