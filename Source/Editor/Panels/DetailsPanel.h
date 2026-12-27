#pragma once

#include "Editor/Core/Panel.h"
#include "Interfaces/Framework/IWorldService.h"

namespace Rvelent {

    class DetailsPanel final : public Panel {
    public:
        DetailsPanel() : Panel("Details") {}
        void OnDraw(EditorContext& ctx) override;

    private:
        enum class ComponentFilter {
            All,
            Transform,
            Mesh,
            Light,
            Camera,
            Rotator,
            RigidBody,
            Collider
        };

        EntityId m_LastEntity = kNullEntity;
        ComponentFilter m_SelectedComponent = ComponentFilter::All;
    };

}
