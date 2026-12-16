#include "SDLAudioSystem.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"
#include "Interfaces/Framework/IWorldService.h"

namespace Rvelent {

    bool SDLAudioSystem::Initialize(bool headless) {
        m_Headless = headless;
        if (m_Headless) {
            RV_CORE_INFO("[Audio_SDL] Headless boot; using silent null audio device");
            return true;
        }

        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            RV_CORE_WARN("[Audio_SDL] SDL_InitSubSystem(SDL_INIT_AUDIO) failed: {}; using silent mode", SDL_GetError());
            return true;
        }

        m_DeviceId = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
        if (m_DeviceId == 0) {
            RV_CORE_WARN("[Audio_SDL] No playback device available: {}; using silent mode", SDL_GetError());
            return true;
        }

        int sampleFrames = 0;
        if (!SDL_GetAudioDeviceFormat(m_DeviceId, &m_DeviceSpec, &sampleFrames) || m_DeviceSpec.freq <= 0) {
            m_DeviceSpec.format = SDL_AUDIO_F32;
            m_DeviceSpec.channels = 2;
            m_DeviceSpec.freq = 48000;
        }
        m_DeviceReady = true;
        RV_CORE_INFO("[Audio_SDL] Playback device ready ({} Hz, {} channels)", m_DeviceSpec.freq, m_DeviceSpec.channels);
        return true;
    }

    void SDLAudioSystem::SetListener(const glm::vec3& position, const glm::vec3& forward, const glm::vec3& up) {
        m_ListenerPosition = position;
        m_ListenerForward = glm::length(forward) > 0.001f ? glm::normalize(forward) : glm::vec3(1.0f, 0.0f, 0.0f);
        m_ListenerUp = glm::length(up) > 0.001f ? glm::normalize(up) : glm::vec3(0.0f, 0.0f, 1.0f);
    }

    bool SDLAudioSystem::IsDeviceReady() const {
        return m_DeviceReady;
    }

    float SDLAudioSystem::GetMasterVolume() const {
        return m_MasterVolume;
    }

    void SDLAudioSystem::SetMasterVolume(float volume) {
        m_MasterVolume = std::clamp(volume, 0.0f, 1.0f);
    }

    void SDLAudioSystem::ApplyVoiceGain(Voice& voice) {
        if (!voice.stream) {
            return;
        }
        float spatialGain = 1.0f;
        if (voice.params.spatial) {
            const float distance = glm::length(voice.params.position - m_ListenerPosition);
            const float minDistance = std::max(0.001f, voice.params.minDistance);
            const float maxDistance = std::max(minDistance, voice.params.maxDistance);
            float attenuation = 1.0f;
            if (distance > minDistance) {
                const float t = std::clamp((distance - minDistance) / (maxDistance - minDistance), 0.0f, 1.0f);
                attenuation = 1.0f - t;
                attenuation *= attenuation;
            }
            spatialGain = attenuation;
        }
        const float gain = std::clamp(m_MasterVolume * voice.params.volume * spatialGain, 0.0f, 1.0f);
        SDL_SetAudioStreamGain(voice.stream, gain);
    }

    AudioVoiceId SDLAudioSystem::CreateStreamFromData(const void* data, int byteCount,
                                                      const SDL_AudioSpec& sourceSpec,
                                                      const AudioPlayParams& params) {
        if (!m_DeviceReady || !data || byteCount <= 0) {
            return kInvalidAudioVoice;
        }

        SDL_AudioStream* stream = SDL_CreateAudioStream(&sourceSpec, &m_DeviceSpec);
        if (!stream) {
            RV_CORE_WARN("[Audio_SDL] SDL_CreateAudioStream failed: {}", SDL_GetError());
            return kInvalidAudioVoice;
        }
        if (!SDL_BindAudioStream(m_DeviceId, stream)) {
            RV_CORE_WARN("[Audio_SDL] SDL_BindAudioStream failed: {}", SDL_GetError());
            SDL_DestroyAudioStream(stream);
            return kInvalidAudioVoice;
        }
        if (!SDL_PutAudioStreamData(stream, data, byteCount)) {
            RV_CORE_WARN("[Audio_SDL] Failed to queue audio data: {}", SDL_GetError());
            SDL_UnbindAudioStream(stream);
            SDL_DestroyAudioStream(stream);
            return kInvalidAudioVoice;
        }
        SDL_FlushAudioStream(stream);

        const AudioVoiceId voiceId = m_NextVoiceId++;
        Voice& voice = m_Voices[voiceId];
        voice.stream = stream;
        voice.params = params;
        voice.params.volume = std::clamp(params.volume, 0.0f, 1.0f);
        voice.params.minDistance = std::max(0.001f, params.minDistance);
        voice.params.maxDistance = std::max(voice.params.minDistance, params.maxDistance);
        ApplyVoiceGain(voice);
        return voiceId;
    }

    AudioVoiceId SDLAudioSystem::PlayWav(std::string_view vfsOrFilePath, const AudioPlayParams& params) {
        if (!m_DeviceReady) {
            return kInvalidAudioVoice;
        }

        const std::filesystem::path physicalPath = VFS::Resolve(vfsOrFilePath);
        SDL_AudioSpec sourceSpec{};
        Uint8* audioBuffer = nullptr;
        Uint32 audioLength = 0;
        if (!SDL_LoadWAV(physicalPath.string().c_str(), &sourceSpec, &audioBuffer, &audioLength)) {
            RV_CORE_WARN("[Audio_SDL] Failed to load WAV '{}': {}", vfsOrFilePath, SDL_GetError());
            return kInvalidAudioVoice;
        }

        const AudioVoiceId voiceId = CreateStreamFromData(audioBuffer, static_cast<int>(audioLength), sourceSpec, params);
        SDL_free(audioBuffer);
        return voiceId;
    }

    AudioVoiceId SDLAudioSystem::PlayTone(float frequencyHz, float durationSeconds, const AudioPlayParams& params) {
        if (!m_DeviceReady) {
            return kInvalidAudioVoice;
        }

        constexpr int kSampleRate = 48000;
        const float frequency = std::clamp(frequencyHz, 20.0f, 20000.0f);
        const float duration = std::clamp(durationSeconds, 0.01f, 60.0f);
        const int sampleCount = static_cast<int>(kSampleRate * duration);
        std::vector<int16_t> samples(static_cast<size_t>(sampleCount));
        for (int i = 0; i < sampleCount; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
            float envelope = 1.0f;
            const float fade = std::min(0.02f, duration * 0.5f);
            envelope = std::min(envelope, t / fade);
            envelope = std::min(envelope, (duration - t) / fade);
            envelope = std::clamp(envelope, 0.0f, 1.0f);
            samples[static_cast<size_t>(i)] = static_cast<int16_t>(std::sin(2.0f * 3.14159265358979323846f * frequency * t) * 32767.0f * envelope);
        }

        SDL_AudioSpec sourceSpec{};
        sourceSpec.format = SDL_AUDIO_S16;
        sourceSpec.channels = 1;
        sourceSpec.freq = kSampleRate;
        const int byteCount = static_cast<int>(samples.size() * sizeof(int16_t));
        return CreateStreamFromData(samples.data(), byteCount, sourceSpec, params);
    }

    uint32_t SDLAudioSystem::GetActiveVoiceCount() const {
        return static_cast<uint32_t>(m_Voices.size());
    }

    void SDLAudioSystem::StopVoice(AudioVoiceId voiceId) {
        const auto it = m_Voices.find(voiceId);
        if (it == m_Voices.end()) {
            return;
        }
        if (it->second.stream) {
            SDL_UnbindAudioStream(it->second.stream);
            SDL_DestroyAudioStream(it->second.stream);
        }
        m_Voices.erase(it);
    }

    void SDLAudioSystem::StopAll() {
        for (auto& [voiceId, voice] : m_Voices) {
            if (voice.stream) {
                SDL_UnbindAudioStream(voice.stream);
                SDL_DestroyAudioStream(voice.stream);
            }
        }
        m_Voices.clear();
    }

    void SDLAudioSystem::Update(float /*dt*/, IWorldService* world) {
        if (!m_DeviceReady) {
            return;
        }

        if (world) {
            const EntityId camera = world->GetPrimaryCameraEntity();
            if (camera != kNullEntity) {
                TransformData transform;
                if (world->GetTransform(camera, transform)) {
                    glm::mat4 rotation(1.0f);
                    rotation = glm::rotate(rotation, glm::radians(transform.rotationEuler.z), glm::vec3(0.0f, 0.0f, 1.0f));
                    rotation = glm::rotate(rotation, glm::radians(transform.rotationEuler.x), glm::vec3(1.0f, 0.0f, 0.0f));
                    rotation = glm::rotate(rotation, glm::radians(transform.rotationEuler.y), glm::vec3(0.0f, 1.0f, 0.0f));
                    const glm::vec3 forward = glm::normalize(glm::vec3(rotation * glm::vec4(1.0f, 0.0f, 0.0f, 0.0f)));
                    const glm::vec3 up = glm::normalize(glm::vec3(rotation * glm::vec4(0.0f, 0.0f, 1.0f, 0.0f)));
                    SetListener(transform.position, forward, up);
                }
            }
        }

        for (auto it = m_Voices.begin(); it != m_Voices.end();) {
            ApplyVoiceGain(it->second);
            if (it->second.stream && SDL_GetAudioStreamQueued(it->second.stream) == 0) {
                SDL_UnbindAudioStream(it->second.stream);
                SDL_DestroyAudioStream(it->second.stream);
                it = m_Voices.erase(it);
            } else {
                ++it;
            }
        }
    }

    void SDLAudioSystem::Shutdown() {
        StopAll();
        if (m_DeviceId != 0) {
            SDL_CloseAudioDevice(m_DeviceId);
            m_DeviceId = 0;
        }
        m_DeviceReady = false;
        if (!m_Headless) {
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
            if (SDL_WasInit(0) == 0) {
                SDL_Quit();
            }
        }
    }

}
