#pragma once

#include "Addons/Frameworks/World/Scene_EnTT/Source/SceneControllerBase.h"

namespace Rvelent {

    class DefaultSceneController final : public SceneControllerBase {
    public:
        DefaultSceneController();
        ~DefaultSceneController() override = default;

        std::string_view GetName() const override { return "DefaultSceneController"; }

        void OnSceneStart(SceneContext& ctx) override;
        void OnSceneTick(SceneContext& ctx, float deltaTime) override;
    };

}
