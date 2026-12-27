#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "Editor/Core/EditorCommandHistory.h"
#include "Interfaces/Editor/IEditorExtension.h"
#include "Interfaces/Framework/IWorldService.h"

namespace Rvelent {

    class IProjectSession;
    class RvelentEngine;

    struct EditorPreferences {
        float cameraMoveSpeed = 4.0f;
        float cameraFastMultiplier = 2.5f;
        float mouseSensitivity = 0.18f;
        bool showEngineContent = false;
        bool showPluginContent = true;
        bool lockLayout = false;
        int32_t maxUndoSteps = 64;
        int32_t maxRecentProjects = 10;
    };

    struct EngineLaunchConfig {
        std::string rendererBackend = "Diligent";
        uint32_t defaultWindowWidth = 1600;
        uint32_t defaultWindowHeight = 900;
        bool defaultVSync = true;
        int32_t workerThreadCount = 0; // 0 = Auto
        std::map<std::string, std::string> activeModules;
        std::map<std::string, std::string> addonBackends;
        std::vector<std::string> disabledAddons;
    };

    /**
     * @brief Shared Editor state passed to all modular IEditorPanel implementations.
     */
    struct EditorContext {
        RvelentEngine* engine = nullptr;
        IProjectSession* simulation = nullptr;
        IWorldService* world = nullptr;
        EntityId selectedEntity = kNullEntity;

        std::filesystem::path currentLevelPath;
        std::filesystem::path contentCurrentDir;
        std::filesystem::path contentActiveRoot;
        std::filesystem::path selectedAssetPath;

        EditorPreferences preferences;
        EngineLaunchConfig engineConfig;
        bool restartRequired = false;

        bool isPIEPlaying = false;
        bool viewportHovered = false;
        bool resetLayoutRequested = false;

        bool openNewLevelModal = false;
        bool openNewFolderModal = false;
        bool openProjectBrowserModal = false;
        bool closeProjectBrowserModal = false;
        int requestedProjectTab = 0; // 0 = Recent, 1 = All Projects, 2 = New Project

        EditorCommandHistory commandHistory;
        std::string activeSceneEditBaseline;
        std::vector<EditorSpawnItem> extensionSpawnItems;

        // Action callbacks wired by EditorLayer coordinator
        std::function<void(const std::filesystem::path&)> openProjectFn;
        std::function<void(const std::filesystem::path&)> openLevelFn;
        std::function<void(const std::string&, LevelTemplateKind, const std::filesystem::path&)> createLevelFn;
        std::function<void(const std::string&)> createFolderFn;
        std::function<void()> saveLevelFn;
        std::function<void(bool)> syncPIEFn;
        std::function<void()> openSettingsFn;
        std::function<void()> openAddonsFn;
        std::function<void()> saveAndRestartFn;
        std::function<void()> cancelRestartFn;
        std::function<void(const std::filesystem::path& targetDir, std::function<void(const std::filesystem::path&)> onImported)> importAssetDialogFn;
        std::function<void()> browseProjectDialogFn;
        std::function<void(const std::filesystem::path& defaultDir, std::function<void(const std::filesystem::path&)> onPicked)> browseFolderDialogFn;
        std::function<void(const std::string& label, const std::string& beforeJson)> commitSceneUndoFn;
        std::function<void()> undoFn;
        std::function<void()> redoFn;
    };

}
