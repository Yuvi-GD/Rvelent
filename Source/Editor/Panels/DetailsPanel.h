#pragma once

#include "Interfaces/Editor/IEditorPanel.h"
#include "Interfaces/Framework/IWorldService.h"

namespace Rvelent {

    class DetailsPanel final : public IEditorPanel {
    public:
        std::string_view GetTitle() const override { return "Details"; }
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
