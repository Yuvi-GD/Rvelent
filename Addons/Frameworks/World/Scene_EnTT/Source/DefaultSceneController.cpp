#include "Addons/Frameworks/World/Scene_EnTT/Source/DefaultSceneController.h"
#include "Kernel/Diagnostics/Log.h"

namespace Rvelent {

    DefaultSceneController::DefaultSceneController()
        : SceneControllerBase(SceneControllerConfig{
              .defaultLevelPath = "", // Resolve active project's startupLevel or engine default
              .ensurePrimaryCamera = true,
          }) {}

    void DefaultSceneController::OnSceneStart(SceneContext& ctx) {
        SceneControllerBase::OnSceneStart(ctx);
        RV_INFO("DefaultSceneController active");
    }

    void DefaultSceneController::OnSceneTick(SceneContext& ctx, float deltaTime) {
        SceneControllerBase::OnSceneTick(ctx, deltaTime);
    }

}
