#pragma once

#include "Editor/Core/Panel.h"
#include "Scene/WorldService.h"

namespace Rvelent {

    class OutlinerPanel final : public Panel {
    public:
        OutlinerPanel() : Panel("Outliner") {}
        void OnDraw(EditorContext& ctx) override;

    private:
        void DrawEntityNode(EditorContext& ctx, EntityId entity, EntityId sceneRoot);

        char m_Filter[128]{};
        EntityId m_PendingDelete = kNullEntity;
    };

}
