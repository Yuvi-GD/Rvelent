#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include "Runtime/Core/Export.h"
#include "Runtime/Core/Types.h"
#include "Runtime/Interfaces/Core/IModule.h"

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
        virtual Scene* GetActiveScene() = 0;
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

    struct EditorExtensionBinaryExport {
        uint32_t magic = kModuleMagic;
        uint32_t abiVersion = kModuleAbiVersion;
        bool isDebugBuild = kModuleIsDebugBuild;
        IEditorExtension* (*createExtensionFn)() = nullptr;
        void (*destroyExtensionFn)(IEditorExtension*) = nullptr;
    };

}

#define RV_EXPORT_EDITOR_EXTENSION(ExtClass)                                                           \
    extern "C" RV_EXPORT const ::Rvelent::EditorExtensionBinaryExport* RvelentExportEditorExtension() { \
        static const ::Rvelent::EditorExtensionBinaryExport kExport{                                   \
            .magic = ::Rvelent::kModuleMagic,                                                          \
            .abiVersion = ::Rvelent::kModuleAbiVersion,                                                \
            .isDebugBuild = ::Rvelent::kModuleIsDebugBuild,                                            \
            .createExtensionFn = []() -> ::Rvelent::IEditorExtension* { return new ExtClass(); },      \
            .destroyExtensionFn = [](::Rvelent::IEditorExtension* ext) { delete ext; }                 \
        };                                                                                             \
        return &kExport;                                                                               \
    }
