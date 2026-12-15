#pragma once

#include "Kernel/KernelHost/Layer.h"

namespace Rvelent {

    class GameLayer final : public Layer {
    public:
        GameLayer() : Layer("GameLayer") {}
        ~GameLayer() override = default;

        void OnAttach(RvelentEngine& engine) override;
        void OnDetach() override;
        void OnUpdate(float deltaTime) override;

    private:
        RvelentEngine* m_Engine = nullptr;
    };

}
