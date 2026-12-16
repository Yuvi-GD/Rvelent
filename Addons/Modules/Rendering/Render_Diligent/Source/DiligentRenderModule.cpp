#include "Addons/Modules/Rendering/Render_Diligent/Source/DiligentEditorBridge.h"
#include "Addons/Modules/Rendering/Render_Diligent/Source/DiligentRenderer.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Services/ServiceRegistry.h"
#include "Interfaces/Assets/IAssetImporter.h"
#include "Interfaces/Core/IModule.h"
#include "Interfaces/Platform/IWindow.h"

namespace Rvelent {

#ifdef RVELENT_RENDERER_DILIGENT
    class DiligentRenderModule final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "Render_Diligent",
                .displayName = "Diligent Engine Renderer",
                .version = "0.1.0",
                .scope = ModuleScope::EngineRuntime,
                .provides = {"IRenderer"},
                .requiresInterfaces = {"IWindow"},
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            auto* window = host.GetServices().TryGet<IWindow>();
            if (!window || !window->GetNativeHandle()) {
                return std::unexpected(Error{"DiligentRenderModule requires a valid IWindow service"});
            }

            auto renderer = CreateScope<DiligentRenderer>();
            DiligentRenderer* rendererRaw = renderer.get();
            const RenderInitParams params{
                .nativeWindowHandle = window->GetNativeHandle(),
                .width = window->GetWidth(),
                .height = window->GetHeight(),
                .vsync = window->IsVSync(),
                .assetImporter = host.GetServices().TryGet<IAssetImporter>(),
            };
            if (auto res = renderer->Initialize(params); !res) {
                return std::unexpected(res.error());
            }

            host.GetServices().Register<IRenderer>(std::move(renderer));
            host.GetServices().RegisterExternal<IRenderDiligentService>(rendererRaw);
            RV_CORE_INFO("[Render_Diligent] IRenderDiligentService registered (debug lines, custom viewport passes)");
#ifdef RVELENT_HAS_EDITOR_BRIDGE
            if (!host.IsShippingBuild()) {
                host.GetServices().RegisterExternal<IEditorRenderBridge>(&m_EditorBridge);
            }
#endif
            return {};
        }

        void Shutdown(IModuleHost& host) override {
            host.GetServices().Unregister<IRenderDiligentService>();
#ifdef RVELENT_HAS_EDITOR_BRIDGE
            m_EditorBridge.Shutdown();
            host.GetServices().Unregister<IEditorRenderBridge>();
#endif
            if (auto* renderer = host.GetServices().TryGet<IRenderer>()) {
                renderer->Shutdown();
            }
            host.GetServices().Unregister<IRenderer>();
        }

    private:
#ifdef RVELENT_HAS_EDITOR_BRIDGE
        DiligentEditorBridge m_EditorBridge;
#endif
    };

    Scope<IModule> CreateDiligentRenderModule() {
        return CreateScope<DiligentRenderModule>();
    }
#endif

}

#ifdef RVELENT_RENDERER_DILIGENT
#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
RV_EXPORT_DYNAMIC_MODULE(Rvelent::DiligentRenderModule, "Render_Diligent")
#endif
#endif
