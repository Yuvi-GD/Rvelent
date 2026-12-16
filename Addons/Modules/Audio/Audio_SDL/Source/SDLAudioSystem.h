#pragma once

#include <unordered_map>

#include <glm/glm.hpp>
#include <SDL3/SDL_audio.h>

#include "Audio_SDL/AudioService.h"

namespace Rvelent {

    class IWorldService;

    class SDLAudioSystem final : public IAudioService {
    public:
        bool Initialize(bool headless);
        void Update(float dt, IWorldService* world);
        void Shutdown();

        bool IsDeviceReady() const override;
        AudioVoiceId PlayWav(std::string_view vfsOrFilePath, const AudioPlayParams& params = {}) override;
        AudioVoiceId PlayTone(float frequencyHz, float durationSeconds, const AudioPlayParams& params = {}) override;
        void StopVoice(AudioVoiceId voiceId) override;
        void StopAll() override;
        void SetMasterVolume(float volume) override;
        float GetMasterVolume() const override;
        void SetListener(const glm::vec3& position, const glm::vec3& forward, const glm::vec3& up) override;
        uint32_t GetActiveVoiceCount() const override;

    private:
        struct Voice {
            SDL_AudioStream* stream = nullptr;
            AudioPlayParams params{};
        };

        void ApplyVoiceGain(Voice& voice);
        AudioVoiceId CreateStreamFromData(const void* data, int byteCount, const SDL_AudioSpec& sourceSpec, const AudioPlayParams& params);

        bool m_Headless = false;
        bool m_DeviceReady = false;
        float m_MasterVolume = 1.0f;
        SDL_AudioDeviceID m_DeviceId = 0;
        SDL_AudioSpec m_DeviceSpec{};
        AudioVoiceId m_NextVoiceId = 1;
        glm::vec3 m_ListenerPosition{0.0f};
        glm::vec3 m_ListenerForward{1.0f, 0.0f, 0.0f};
        glm::vec3 m_ListenerUp{0.0f, 0.0f, 1.0f};
        std::unordered_map<AudioVoiceId, Voice> m_Voices;
    };

}
