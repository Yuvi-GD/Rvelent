#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "Interfaces/Framework/IWorldService.h"
#include "Kernel/InterfaceId.h"
#include "Kernel/Types.h"

namespace Rvelent {

    /**
     * @brief Passive metadata parsed from a project's .rproj file.
     */
    struct ProjectDescriptor {
        std::string name;
        std::string description;
        std::string engineVersion = "0.1";
        std::string startupLevel = "project://Levels/Main.rlevel";
        std::string gameManagerClass = "GameManager";
        std::vector<std::string> enabledPlugins;
        std::filesystem::path projectDir;
        std::filesystem::path projectFilePath;
    };

    /**
     * @brief Detached runtime project & simulation session interface shared by
     *        Headless Tools, Standalone Game, and Editor Play-In-Editor / Edit viewport.
     */
    class IProjectSession {
    public:
        RV_INTERFACE_NAME(IProjectSession)
        virtual ~IProjectSession() = default;

        virtual Result<void> OpenProject(const std::filesystem::path& rprojPath, bool editorMode = false) = 0;
        virtual bool HasActiveProject() const = 0;
        virtual const ProjectDescriptor& GetActiveProject() const = 0;
        virtual ProjectDescriptor& GetActiveProjectMutable() = 0;
        virtual Result<void> LoadLevel(const std::filesystem::path& levelPath) = 0;
        virtual Result<std::filesystem::path> CreateLevelFromTemplate(
            const std::string& levelName,
            LevelTemplateKind kind,
            const std::filesystem::path& targetDir = {}) = 0;
        virtual Result<void> SaveLevel(const std::filesystem::path& levelPath = {}) = 0;

        virtual void StartSimulation(bool isPIE, bool captureSnapshot) = 0;
        virtual void StopSimulation(bool restoreSnapshot) = 0;
        virtual void StepSimulation(float deltaTime) = 0;
        virtual bool IsSimulating() const = 0;
        virtual bool IsPIE() const = 0;

        virtual const std::filesystem::path& GetCurrentLevelPath() const = 0;
        virtual void SetCurrentLevelPath(const std::filesystem::path& path) = 0;
        virtual IWorldService* GetWorld() const = 0;
    };

}
