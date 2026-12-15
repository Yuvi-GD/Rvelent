#pragma once

#include <entt/entt.hpp>

#include "Interfaces/Editor/IEditorPanel.h"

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
            Rotator
        };

        entt::entity m_LastEntity = entt::null;
        ComponentFilter m_SelectedComponent = ComponentFilter::All;
    };

}
