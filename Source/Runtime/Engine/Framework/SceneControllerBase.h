#pragma once

#include <string>
#include "Runtime/Interfaces/Framework/ISceneController.h"

namespace Rvelent {

    struct SceneControllerConfig {
        std::string defaultLevelPath; // Empty = use active project's startupLevel or engine://Starter/Levels/Showcase.rlevel
        bool ensurePrimaryCamera = true;
    };

    /**
     * @brief Opt-in default scene controller for standalone & Play-In-Editor runs.
     */
    class SceneControllerBase : public ISceneController {
    public:
        explicit SceneControllerBase(SceneControllerConfig config = {});
        ~SceneControllerBase() override = default;

        std::string_view GetName() const override { return "SceneControllerBase"; }

        void OnSceneStart(SceneContext& ctx) override;
        void OnSceneTick(SceneContext& ctx, float deltaTime) override;
        void OnSceneStop(SceneContext& ctx) override;

        const SceneControllerConfig& GetConfig() const { return m_Config; }

    protected:
        bool LoadLevelVirtual(SceneContext& ctx, const std::string& virtualPath);
        void EnsureDefaultCamera(SceneContext& ctx);

        SceneControllerConfig m_Config;
    };

}
