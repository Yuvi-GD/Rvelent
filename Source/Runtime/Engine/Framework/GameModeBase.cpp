#include "Runtime/Engine/Framework/GameModeBase.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Framework/WorldContext.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"
#include "Runtime/Engine/Scene/SceneSerializer.h"

namespace Rvelent {

    GameModeBase::GameModeBase(GameModeConfig config)
        : m_Config(std::move(config)) {}

    void GameModeBase::OnBeginPlay(WorldContext& world) {
        if (!world.IsValid()) {
            return;
        }

        // In Editor PIE, preserve the user's open scene rather than overwriting it.
        if (!world.isEditorPIE && !m_Config.defaultLevelPath.empty()) {
            LoadLevelVirtual(world, m_Config.defaultLevelPath);
        }

        if (m_Config.ensurePrimaryCamera) {
            EnsureDefaultCamera(world);
        }

        RV_CORE_INFO("[{}] BeginPlay (PIE={})", GetName(), world.isEditorPIE ? "true" : "false");
    }

    void GameModeBase::OnTick(WorldContext& /*world*/, float /*deltaTime*/) {
    }

    void GameModeBase::OnEndPlay(WorldContext& /*world*/) {
        RV_CORE_INFO("[{}] EndPlay", GetName());
    }

    bool GameModeBase::LoadLevelVirtual(WorldContext& world, const std::string& virtualPath) {
        if (!world.scene) {
            return false;
        }
        const auto physicalPath = VFS::Resolve(virtualPath);
        if (auto res = SceneSerializer::LoadFromFile(*world.scene, physicalPath); !res) {
            RV_WARN("[{}] Could not load level '{}': {}", GetName(), virtualPath, res.error().message);
            return false;
        }
        OnLevelLoaded(world, virtualPath);
        return true;
    }

    void GameModeBase::EnsureDefaultCamera(WorldContext& world) {
        if (!world.scene) {
            return;
        }
        auto& reg = world.scene->GetRegistry();
        auto camView = reg.view<CameraComponent>();
        if (camView.begin() != camView.end()) {
            return;
        }

        auto cam = world.scene->CreateEntity("Default GameMode Camera");
        auto& tr = reg.get<TransformComponent>(cam);
        tr.position = {0.0f, 2.8f, 6.2f};
        tr.rotationEuler = {-16.0f, -90.0f, 0.0f};
        reg.emplace<CameraComponent>(cam);
    }

}
