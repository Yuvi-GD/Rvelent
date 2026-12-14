#include "Runtime/Engine/Framework/SceneControllerBase.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Framework/SceneContext.h"
#include "Runtime/Engine/Project/Project.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"
#include "Runtime/Engine/Scene/SceneSerializer.h"

namespace Rvelent {

    SceneControllerBase::SceneControllerBase(SceneControllerConfig config)
        : m_Config(std::move(config)) {}

    void SceneControllerBase::OnSceneStart(SceneContext& ctx) {
        if (!ctx.IsValid()) {
            return;
        }

        if (!ctx.isPIE) {
            std::string levelToLoad = m_Config.defaultLevelPath;
            if (levelToLoad.empty()) {
                levelToLoad = ProjectManager::HasActiveProject()
                    ? ProjectManager::GetActiveProject().startupLevel
                    : std::string("engine://Starter/Levels/Showcase.rlevel");
            }
            if (!levelToLoad.empty()) {
                LoadLevelVirtual(ctx, levelToLoad);
            }
        }

        if (m_Config.ensurePrimaryCamera) {
            EnsureDefaultCamera(ctx);
        }

        RV_CORE_INFO("[{}] SceneStart (PIE={})", GetName(), ctx.isPIE ? "true" : "false");
    }

    void SceneControllerBase::OnSceneTick(SceneContext& /*ctx*/, float /*deltaTime*/) {
    }

    void SceneControllerBase::OnSceneStop(SceneContext& /*ctx*/) {
        RV_CORE_INFO("[{}] SceneStop", GetName());
    }

    bool SceneControllerBase::LoadLevelVirtual(SceneContext& ctx, const std::string& virtualPath) {
        if (!ctx.scene) {
            return false;
        }
        const auto physicalPath = VFS::Resolve(virtualPath);
        if (auto res = SceneSerializer::LoadFromFile(*ctx.scene, physicalPath); !res) {
            RV_WARN("[{}] Could not load level '{}': {}", GetName(), virtualPath, res.error().message);
            return false;
        }
        OnLevelLoaded(ctx, virtualPath);
        return true;
    }

    void SceneControllerBase::EnsureDefaultCamera(SceneContext& ctx) {
        if (!ctx.scene) {
            return;
        }
        auto& reg = ctx.scene->GetRegistry();
        auto camView = reg.view<CameraComponent>();
        if (camView.begin() != camView.end()) {
            return;
        }

        auto cam = ctx.scene->CreateEntity("Default Camera");
        auto& tr = reg.get<TransformComponent>(cam);
        tr.position = {0.0f, -6.2f, 2.8f};
        tr.rotationEuler = {-16.0f, 0.0f, 90.0f};
        reg.emplace<CameraComponent>(cam);
    }

}
