#pragma once

#include <cstdint>
#include <glm/glm.hpp>

namespace Rvelent {

    /**
     * @brief Spatialization mode for a playing audio source.
     */
    enum class AudioSpatialMode : uint8_t {
        TwoD = 0,
        ThreeD
    };

    /**
     * @brief Listener transform driving 3D audio attenuation (Z-Up world space).
     */
    struct AudioListenerState {
        glm::vec3 position{0.0f};
        glm::vec3 forward{1.0f, 0.0f, 0.0f};
        glm::vec3 up{0.0f, 0.0f, 1.0f};
    };

    /**
     * @brief Playback parameters shared across audio backends.
     */
    struct AudioPlaySettings {
        float volume = 1.0f;
        float pitch = 1.0f;
        bool loop = false;
        AudioSpatialMode spatialMode = AudioSpatialMode::TwoD;
    };

}
