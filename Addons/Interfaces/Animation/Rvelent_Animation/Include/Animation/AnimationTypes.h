#pragma once

#include <cstdint>
#include <string>

namespace Rvelent {

    /**
     * @brief How a skeletal clip advances when it reaches its end.
     */
    enum class AnimationPlayMode : uint8_t {
        Once = 0,
        Loop,
        PingPong
    };

    /**
     * @brief Basic metadata for a loaded animation clip.
     */
    struct AnimationClipInfo {
        std::string name;
        float duration = 0.0f;
        float ticksPerSecond = 30.0f;
        bool looping = true;
    };

    /**
     * @brief Playback parameters applied to a skeletal clip instance.
     */
    struct AnimationPlayParams {
        std::string clip;
        float speed = 1.0f;
        float blendWeight = 1.0f;
        AnimationPlayMode mode = AnimationPlayMode::Loop;
    };

}
