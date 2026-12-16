#pragma once

#include <cstdint>
#include <string_view>

#include <glm/glm.hpp>

#include "Kernel/InterfaceId.h"

namespace Rvelent {

    using AudioVoiceId = uint64_t;
    inline constexpr AudioVoiceId kInvalidAudioVoice = 0;

    struct AudioPlayParams {
        float volume = 1.0f;
        bool spatial = false;
        glm::vec3 position{0.0f, 0.0f, 0.0f};
        float minDistance = 1.0f;
        float maxDistance = 35.0f;
    };

    class IAudioService {
    public:
        RV_INTERFACE_NAME(IAudioService)
        virtual ~IAudioService() = default;

        virtual bool IsDeviceReady() const = 0;
        virtual AudioVoiceId PlayWav(std::string_view vfsOrFilePath, const AudioPlayParams& params = {}) = 0;
        virtual AudioVoiceId PlayTone(float frequencyHz, float durationSeconds, const AudioPlayParams& params = {}) = 0;
        virtual void StopVoice(AudioVoiceId voiceId) = 0;
        virtual void StopAll() = 0;

        virtual void SetMasterVolume(float volume) = 0;
        virtual float GetMasterVolume() const = 0;
        virtual void SetListener(const glm::vec3& position, const glm::vec3& forward, const glm::vec3& up) = 0;
        virtual uint32_t GetActiveVoiceCount() const = 0;
    };

}
