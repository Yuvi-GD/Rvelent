#pragma once

#include <entt/entt.hpp>
#include "Interfaces/Editor/IEditorPanel.h"

namespace Rvelent {

    class OutlinerPanel final : public IEditorPanel {
    public:
        std::string_view GetTitle() const override { return "Outliner"; }
        void OnDraw(EditorContext& ctx) override;

    private:
        void DrawEntityNode(EditorContext& ctx, entt::entity entity, entt::entity sceneRoot);

        char m_Filter[128]{};
        entt::entity m_PendingDelete = entt::null;
    };

}
