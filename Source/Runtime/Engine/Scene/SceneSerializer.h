#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include "Runtime/Core/Types.h"

namespace Rvelent {

    class Scene;

    enum class LevelTemplateKind : uint8_t {
        Blank = 0,
        BasicLit,
        Showcase
    };

    class SceneSerializer {
    public:
        static void BuildFromTemplate(Scene& scene, LevelTemplateKind kind, std::string_view rootName = "Scene Root");

        static std::string SerializeToString(const Scene& scene);
        static bool DeserializeFromString(Scene& scene, const std::string& jsonText);

        static Result<void> SaveToFile(const Scene& scene, const std::filesystem::path& path);
        static Result<void> LoadFromFile(Scene& scene, const std::filesystem::path& path);
    };

}
