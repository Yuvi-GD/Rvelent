#pragma once

#include <filesystem>
#include <string>
#include "Runtime/Core/Types.h"

namespace Rvelent {

    class Scene;

    class SceneSerializer {
    public:
        static std::string SerializeToString(const Scene& scene);
        static bool DeserializeFromString(Scene& scene, const std::string& jsonText);

        static Result<void> SaveToFile(const Scene& scene, const std::filesystem::path& path);
        static Result<void> LoadFromFile(Scene& scene, const std::filesystem::path& path);
    };

}
