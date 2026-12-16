#pragma once

#include <filesystem>
#include <string>

#include "Interfaces/Framework/IWorldService.h"
#include "Kernel/InterfaceId.h"
#include "Kernel/Types.h"

namespace Rvelent {

    /**
     * @brief Detached runtime simulation session interface shared by Headless Tools,
     *        Standalone Game, and Editor Play-In-Editor / Edit viewport.
     */
    class ISimulationSession {
    public:
        RV_INTERFACE_NAME(ISimulationSession)
        virtual ~ISimulationSession() = default;

        virtual Result<void> OpenProject(const std::filesystem::path& rprojPath, bool editorMode = false) = 0;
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
