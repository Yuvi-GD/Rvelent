#include "Game/GameLayer.h"
#include "Runtime/Core/Diagnostics/Log.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Core/RvelentEngine.h"
#include "Runtime/Engine/Scene/SceneSerializer.h"

namespace Rvelent {

    void GameLayer::OnAttach(RvelentEngine& engine) {
        m_Engine = &engine;

        const auto levelPath = VFS::Resolve("content://Levels/Default.rlevel");
        if (auto res = SceneSerializer::LoadFromFile(engine.GetActiveScene(), levelPath); !res) {
            RV_WARN("Could not load Default.rlevel: {}", res.error().message);
        }

        RV_INFO("GameLayer attached (standalone runtime)");
    }

    void GameLayer::OnDetach() {
        m_Engine = nullptr;
    }

    void GameLayer::OnUpdate(float /*deltaTime*/) {
    }

}
