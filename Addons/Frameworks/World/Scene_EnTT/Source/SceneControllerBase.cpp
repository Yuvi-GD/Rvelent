#include "Addons/Frameworks/World/Scene_EnTT/Source/SceneControllerBase.h"
#include "Interfaces/Framework/IWorldService.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/IO/VFS.h"
#include "Runtime/Project/Project.h"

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
        if (!ctx.world) {
            return false;
        }
        const auto physicalPath = VFS::Resolve(virtualPath);
        if (auto res = ctx.world->LoadFromFile(physicalPath); !res) {
            RV_WARN("[{}] Could not load level '{}': {}", GetName(), virtualPath, res.error().message);
            return false;
        }
        OnLevelLoaded(ctx, virtualPath);
        return true;
    }

    void SceneControllerBase::EnsureDefaultCamera(SceneContext& ctx) {
        if (!ctx.world || ctx.world->GetPrimaryCameraEntity() != kNullEntity) {
            return;
        }

        const EntityId cam = ctx.world->CreateEntity("Default Camera");
        TransformData tr;
        tr.position = {0.0f, -6.2f, 2.8f};
        tr.rotationEuler = {-16.0f, 0.0f, 90.0f};
        ctx.world->SetTransform(cam, tr);
        ctx.world->AddComponent(cam, ComponentKind::Camera);
    }

}
