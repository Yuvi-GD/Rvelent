#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "Runtime/Core/Types.h"

namespace Rvelent {

    class IEditorPanel;
    class IEditorUI;
    class Scene;

    struct EditorSpawnItem {
        std::string category; // e.g. "Shapes", "Lights", "Cinematics"
        std::string label;    // e.g. "Cube", "Directional Light"
        std::function<void(Scene&)> spawnFn;
    };

    /**
     * @brief Guarded Editor host API exposed to Editor extensions and plugins.
     * Prevents plugins from mutating internal EditorLayer state directly.
     */
    class IEditorHost {
    public:
        virtual ~IEditorHost() = default;

        virtual IEditorUI& GetUI() = 0;
        virtual void RegisterPanel(Scope<IEditorPanel> panel) = 0;
        virtual void RegisterSpawnItem(EditorSpawnItem item) = 0;
        virtual void RegisterMenuAction(std::string_view menuName, std::string_view itemLabel, std::function<void()> callback) = 0;
    };

    /**
     * @brief Contract implemented by Editor plugin extensions.
     */
    class IEditorExtension {
    public:
        virtual ~IEditorExtension() = default;

        virtual std::string_view GetName() const = 0;
        virtual void OnRegister(IEditorHost& host) = 0;
        virtual void OnUnregister() = 0;
    };

}
