#include "SDLAudioSystem.h"

#include "Interfaces/Core/IModule.h"
#include "Interfaces/Framework/IWorldService.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Services/ServiceRegistry.h"
#include "Kernel/Services/UpdateScheduler.h"

namespace Rvelent {

    class SDLAudioModule final : public IModule {
    public:
        const ModuleDescriptor& GetDescriptor() const override {
            static const ModuleDescriptor kDesc{
                .abiVersion = kModuleAbiVersion,
                .id = "Audio_SDL",
                .displayName = "SDL3 Audio System",
                .version = "0.1.0",
                .scope = ModuleScope::EngineRuntime,
                .provides = {"IAudioService"},
            };
            return kDesc;
        }

        Result<void> Startup(IModuleHost& host) override {
            m_Audio = CreateScope<SDLAudioSystem>();
            m_Audio->Initialize(host.IsHeadlessBoot());

            host.GetServices().RegisterExternal<IAudioService>(m_Audio.get());

            m_Scheduler = &host.GetScheduler();
            m_Services = &host.GetServices();
            m_UpdateHandle = m_Scheduler->Schedule(
                UpdateStage::Update, UpdatePriority::Medium, "Audio_SDL.Update",
                [this](float deltaTime) {
                    if (!m_Audio) {
                        return;
                    }
                    m_Audio->Update(deltaTime, m_Services->TryGet<IWorldService>());
                });

            if (m_Audio->IsDeviceReady()) {
                RV_CORE_INFO("[Audio_SDL] Initialized with playback device ready");
            } else {
                RV_CORE_INFO("[Audio_SDL] Initialized in silent null-device mode");
            }
            return {};
        }

        void Shutdown(IModuleHost& host) override {
            if (m_Scheduler && m_UpdateHandle.IsValid()) {
                m_Scheduler->Unschedule(m_UpdateHandle);
            }
            m_UpdateHandle = {};
            host.GetServices().Unregister<IAudioService>();
            if (m_Audio) {
                m_Audio->Shutdown();
                m_Audio.reset();
            }
            m_Scheduler = nullptr;
            m_Services = nullptr;
            RV_CORE_INFO("[Audio_SDL] Shut down SDL3 audio system");
        }

    private:
        Scope<SDLAudioSystem> m_Audio;
        UpdateScheduler* m_Scheduler = nullptr;
        ServiceRegistry* m_Services = nullptr;
        ScheduleHandle m_UpdateHandle;
    };

    Scope<IModule> CreateSDLAudioModule() {
        return CreateScope<SDLAudioModule>();
    }

}

#if defined(RVELENT_BUILD_SHARED) && RVELENT_BUILD_SHARED
RV_EXPORT_DYNAMIC_MODULE(Rvelent::SDLAudioModule, "Audio_SDL")
#endif
