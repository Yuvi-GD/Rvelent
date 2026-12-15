#include "Editor/Panels/ContentBrowserPanel.h"

#include <algorithm>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Kernel/Diagnostics/Log.h"
#include "Kernel/Services/EventBus.h"
#include "Kernel/IO/VFS.h"
#include "Runtime/Assets/AssetManager.h"
#include "Kernel/KernelHost/RvelentEngine.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"

namespace Rvelent {

    void ContentBrowserPanel::NavigateTo(EditorContext& ctx, const std::filesystem::path& dir, bool recordHistory) {
        if (dir.empty() || dir == ctx.contentCurrentDir) {
            return;
        }
        if (recordHistory && !ctx.contentCurrentDir.empty()) {
            m_BackHistory.push_back(ctx.contentCurrentDir);
            m_ForwardHistory.clear();
        }
        ctx.contentCurrentDir = dir;
        ctx.selectedAssetPath.clear();
    }

    void ContentBrowserPanel::DrawMountTree(EditorContext& ctx, const std::filesystem::path& dir, const std::string& displayLabel) {
        std::error_code ec;
        std::vector<std::filesystem::path> subDirs;
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (entry.is_directory()) {
                subDirs.push_back(entry.path());
            }
        }
        std::sort(subDirs.begin(), subDirs.end());

        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (dir == ctx.contentActiveRoot) {
            flags |= ImGuiTreeNodeFlags_DefaultOpen;
        }
        if (subDirs.empty()) {
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
        }
        if (ctx.contentCurrentDir == dir) {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        const bool opened = ImGui::TreeNodeEx(dir.string().c_str(), flags, "%s", displayLabel.c_str());
        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
            NavigateTo(ctx, dir);
        }

        if (opened && !subDirs.empty()) {
            for (const auto& sub : subDirs) {
                DrawMountTree(ctx, sub, sub.filename().string());
            }
            ImGui::TreePop();
        }
    }

    void ContentBrowserPanel::OnDraw(EditorContext& ctx) {
        if (!m_Open) {
            return;
        }

        const auto& pal = EditorTheme::GetPalette();

        if (ImGui::Begin("Content Browser", &m_Open)) {
            if (ctx.contentCurrentDir.empty() || !std::filesystem::exists(ctx.contentCurrentDir)) {
                ctx.contentActiveRoot = VFS::GetContentRoot();
                ctx.contentCurrentDir = ctx.contentActiveRoot;
                m_BackHistory.clear();
                m_ForwardHistory.clear();
            }

            auto drawContentCreateMenu = [&]() {
                std::vector<EditorWidgets::ContextMenuEntry> menu{
                    EditorWidgets::ContextMenuEntry::Header("IMPORT"),
                    EditorWidgets::ContextMenuEntry::Item("Import Asset...", [&]() {
                        if (ctx.importAssetDialogFn) {
                            ctx.importAssetDialogFn(ctx.contentCurrentDir, {});
                        }
                    }, static_cast<bool>(ctx.importAssetDialogFn)),
                    EditorWidgets::ContextMenuEntry::Sep(),
                    EditorWidgets::ContextMenuEntry::Header("CREATE"),
                    EditorWidgets::ContextMenuEntry::Item("Folder...", [&]() { ctx.openNewFolderModal = true; }),
                    EditorWidgets::ContextMenuEntry::Item("Level...", [&]() { ctx.openNewLevelModal = true; }),
                    EditorWidgets::ContextMenuEntry::Sep(),
                    EditorWidgets::ContextMenuEntry::Item("Refresh", []() { AssetManager::Refresh(); }),
                };
                EditorWidgets::DrawGroupedMenu(menu);
            };

            if (EditorWidgets::GreenAddButton("+ Add")) {
                EditorWidgets::OpenPopupBelowLastItem("ContentAddPopup");
            }

            if (ImGui::BeginPopup("ContentAddPopup")) {
                drawContentCreateMenu();
                ImGui::EndPopup();
            }

            ImGui::SameLine();
            if (ImGui::Button("Save All") && ctx.saveLevelFn) {
                ctx.saveLevelFn();
            }

            // Back / Forward navigation (no redundant Up button; breadcrumbs cover parent jumps)
            ImGui::SameLine(0.0f, 10.0f);
            const bool canBack = !m_BackHistory.empty();
            if (!canBack) ImGui::BeginDisabled();
            if (ImGui::Button("<##NavBack")) {
                m_ForwardHistory.push_back(ctx.contentCurrentDir);
                const auto prev = m_BackHistory.back();
                m_BackHistory.pop_back();
                NavigateTo(ctx, prev, false);
            }
            if (!canBack) ImGui::EndDisabled();

            ImGui::SameLine(0.0f, 3.0f);
            const bool canForward = !m_ForwardHistory.empty();
            if (!canForward) ImGui::BeginDisabled();
            if (ImGui::Button(">##NavForward")) {
                m_BackHistory.push_back(ctx.contentCurrentDir);
                const auto next = m_ForwardHistory.back();
                m_ForwardHistory.pop_back();
                NavigateTo(ctx, next, false);
            }
            if (!canForward) ImGui::EndDisabled();

            std::filesystem::path owningRoot = VFS::GetContentRoot();
            std::string owningLabel = VFS::HasProjectContentRoot() ? "Content" : "Engine";
            for (const auto& m : VFS::GetMounts()) {
                std::error_code ec;
                const auto rel = std::filesystem::relative(ctx.contentCurrentDir, m.physicalRoot, ec);
                if (!ec && !rel.empty() && !rel.generic_string().starts_with("..")) {
                    owningRoot = m.physicalRoot;
                    owningLabel = m.isEngine ? "Engine" : (!m.isPlugin ? "Content" : m.displayName);
                    break;
                }
            }

            ImGui::SameLine(0.0f, 8.0f);
            {
                std::error_code ec;
                const std::filesystem::path rel = std::filesystem::relative(ctx.contentCurrentDir, owningRoot, ec);
                if (ImGui::Button(owningLabel.c_str())) {
                    NavigateTo(ctx, owningRoot);
                }
                if (!ec && rel != "." && !rel.generic_string().starts_with("..")) {
                    std::filesystem::path accum = owningRoot;
                    for (const auto& part : rel) {
                        accum /= part;
                        ImGui::SameLine(0.0f, 3.0f);
                        ImGui::TextDisabled(">");
                        ImGui::SameLine(0.0f, 3.0f);
                        if (ImGui::Button(part.string().c_str())) {
                            NavigateTo(ctx, accum);
                        }
                    }
                }
            }

            ImGui::SameLine();
            const float rightControlsW = 368.0f;
            const float rightX = ImGui::GetWindowContentRegionMax().x - rightControlsW;
            if (rightX > ImGui::GetCursorPosX() + 12.0f) {
                ImGui::SetCursorPosX(rightX);
            }
            ImGui::SetNextItemWidth(165.0f);
            ImGui::InputTextWithHint("##ContentSearch", "Search Content...", m_Filter, sizeof(m_Filter));
            ImGui::SameLine();
            const char* typeLabels[] = {"All", "Level", "Mesh", "Texture", "Shader"};
            ImGui::SetNextItemWidth(105.0f);
            ImGui::Combo("##ContentType", &m_TypeFilter, typeLabels, IM_ARRAYSIZE(typeLabels));
            ImGui::SameLine();
            if (ImGui::Button("Settings")) {
                ImGui::OpenPopup("ContentSettingsPopup");
            }
            if (ImGui::BeginPopup("ContentSettingsPopup")) {
                ImGui::MenuItem("Show Engine Content", nullptr, &ctx.preferences.showEngineContent);
                ImGui::MenuItem("Show Plugin Content", nullptr, &ctx.preferences.showPluginContent);
                ImGui::EndPopup();
            }

            ImGui::Separator();

            if (ImGui::BeginTable("ContentSplit", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
                ImGui::TableSetupColumn("Folders", ImGuiTableColumnFlags_WidthFixed, 190.0f);
                ImGui::TableSetupColumn("Assets", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableNextRow();

                ImGui::TableSetColumnIndex(0);
                ImGui::BeginChild("ContentFolderTree", ImVec2(0.0f, 0.0f));
                const auto mounts = VFS::GetMounts();
                bool hasPluginMounts = false;
                for (const auto& mount : mounts) {
                    if (!mount.isEngine && !mount.isPlugin) {
                        DrawMountTree(ctx, mount.physicalRoot, "Content");
                    }
                }
                if (ctx.preferences.showEngineContent || !VFS::HasProjectContentRoot()) {
                    for (const auto& mount : mounts) {
                        if (mount.isEngine) {
                            DrawMountTree(ctx, mount.physicalRoot, "Engine");
                        }
                    }
                }
                if (ctx.preferences.showPluginContent) {
                    for (const auto& mount : mounts) {
                        if (mount.isPlugin) {
                            hasPluginMounts = true;
                            break;
                        }
                    }
                    if (hasPluginMounts && ImGui::TreeNodeEx("Plugins", ImGuiTreeNodeFlags_DefaultOpen)) {
                        for (const auto& mount : mounts) {
                            if (mount.isPlugin) {
                                DrawMountTree(ctx, mount.physicalRoot, mount.scheme);
                            }
                        }
                        ImGui::TreePop();
                    }
                }
                ImGui::EndChild();

                ImGui::TableSetColumnIndex(1);
                ImGui::BeginChild("ContentAssetGrid", ImVec2(0.0f, 0.0f));

                if (ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup)
                    && !ImGui::IsAnyItemHovered()
                    && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    ctx.selectedAssetPath.clear();
                }

                if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)
                    && !ctx.selectedAssetPath.empty()
                    && ImGui::IsKeyPressed(ImGuiKey_Delete)) {
                    m_PendingDeletePath = ctx.selectedAssetPath;
                    m_OpenDeleteConfirm = true;
                }

                if (ImGui::BeginPopupContextWindow("ContentEmptyContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
                    drawContentCreateMenu();
                    ImGui::EndPopup();
                }

                std::error_code ec;
                std::vector<std::filesystem::directory_entry> dirs;
                std::vector<std::filesystem::directory_entry> files;
                for (const auto& entry : std::filesystem::directory_iterator(ctx.contentCurrentDir, ec)) {
                    if (!EditorTheme::ContainsCaseInsensitive(entry.path().filename().string(), m_Filter)) {
                        continue;
                    }
                    if (entry.is_directory()) {
                        if (m_TypeFilter == 0) {
                            dirs.push_back(entry);
                        }
                    } else if (entry.is_regular_file()) {
                        const AssetType t = AssetManager::ClassifyExtension(entry.path());
                        if (m_TypeFilter == 0 ||
                            (m_TypeFilter == 1 && t == AssetType::Level) ||
                            (m_TypeFilter == 2 && t == AssetType::Mesh) ||
                            (m_TypeFilter == 3 && t == AssetType::Texture) ||
                            (m_TypeFilter == 4 && t == AssetType::Shader)) {
                            files.push_back(entry);
                        }
                    }
                }

                constexpr float kTileW = 112.0f;
                constexpr float kTileH = 86.0f;
                const float availW = ImGui::GetContentRegionAvail().x;
                const float cellSpan = kTileW + 10.0f;
                const int cols = std::max(1, static_cast<int>(availW / cellSpan));
                int colIdx = 0;

                auto drawTile = [&](const std::filesystem::path& path, bool isDir, const char* kindTag, ImU32 stripCol) {
                    if (colIdx > 0) {
                        ImGui::SameLine(0.0f, 10.0f);
                    }

                    const std::string name = isDir ? path.filename().string() : path.stem().string();
                    const bool isSelected = (path == ctx.selectedAssetPath);
                    const bool isActiveLevel = (!isDir && path == ctx.currentLevelPath);

                    ImGui::PushID(path.string().c_str());
                    const ImVec2 pos = ImGui::GetCursorScreenPos();
                    if (ImGui::InvisibleButton("##Tile", ImVec2(kTileW, kTileH))) {
                        ctx.selectedAssetPath = path;
                    }
                    const bool hovered = ImGui::IsItemHovered();
                    if (!isDir && AssetManager::ClassifyExtension(path) == AssetType::Mesh &&
                        ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
                        const std::string vpath = VFS::ToVirtual(path);
                        ImGui::SetDragDropPayload("RVELENT_ASSET_MESH", vpath.c_str(), vpath.size() + 1);
                        ImGui::Text("Spawn %s", name.c_str());
                        ImGui::EndDragDropSource();
                    }
                    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                        if (isDir) {
                            NavigateTo(ctx, path);
                        } else {
                            const AssetType clickedType = AssetManager::ClassifyExtension(path);
                            if (clickedType == AssetType::Level && ctx.openLevelFn) {
                                ctx.openLevelFn(path);
                            } else if (clickedType == AssetType::Mesh && ctx.engine) {
                                auto& scene = ctx.engine->GetActiveScene();
                                const auto spawned = scene.CreateEntity(path.stem().string());
                                auto& mc = scene.GetRegistry().emplace<MeshComponent>(spawned);
                                mc.assetPath = VFS::ToVirtual(path);
                                mc.color = {1.0f, 1.0f, 1.0f, 1.0f};
                                ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{static_cast<uint64_t>(entt::to_integral(spawned))});
                            }
                        }
                    }

                    if (ImGui::BeginPopupContextItem("TileContextMenu")) {
                        ctx.selectedAssetPath = path;
                        if (isDir) {
                            if (ImGui::MenuItem("Open Folder")) {
                                NavigateTo(ctx, path);
                            }
                        } else {
                            const AssetType clickedType = AssetManager::ClassifyExtension(path);
                            if (clickedType == AssetType::Level && ctx.openLevelFn && ImGui::MenuItem("Open Level")) {
                                ctx.openLevelFn(path);
                            } else if (clickedType == AssetType::Mesh && ctx.engine && ImGui::MenuItem("Spawn in Scene")) {
                                auto& scene = ctx.engine->GetActiveScene();
                                const auto spawned = scene.CreateEntity(path.stem().string());
                                auto& mc = scene.GetRegistry().emplace<MeshComponent>(spawned);
                                mc.assetPath = VFS::ToVirtual(path);
                                mc.color = {1.0f, 1.0f, 1.0f, 1.0f};
                                ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{static_cast<uint64_t>(entt::to_integral(spawned))});
                            }
                        }
                        ImGui::Separator();
                        if (ImGui::MenuItem("Delete...", "Del")) {
                            m_PendingDeletePath = path;
                            m_OpenDeleteConfirm = true;
                        }
                        ImGui::EndPopup();
                    }

                    ImDrawList* dl = ImGui::GetWindowDrawList();
                    const ImVec2 pMax(pos.x + kTileW, pos.y + kTileH);
                    const ImVec4 bgCol = isSelected ? pal.cardSelectedBg : (hovered ? pal.cardHover : pal.cardBg);
                    const ImVec4 borderCol = isSelected ? pal.selectionBorder : pal.cardBorder;
                    dl->AddRectFilled(pos, pMax, EditorTheme::ToCol32(bgCol), 4.0f);
                    dl->AddRectFilled(pos, ImVec2(pMax.x, pos.y + 4.0f), stripCol, 4.0f, ImDrawFlags_RoundCornersTop);
                    dl->AddRect(pos, pMax, EditorTheme::ToCol32(borderCol), 4.0f, 0, isSelected ? 1.5f : 1.0f);

                    dl->AddText(ImVec2(pos.x + 8.0f, pos.y + 11.0f), stripCol, kindTag);
                    if (isActiveLevel) {
                        dl->AddCircleFilled(ImVec2(pMax.x - 12.0f, pos.y + 18.0f), 4.5f, EditorTheme::ToCol32(pal.successBadge));
                    }

                    dl->PushClipRect(ImVec2(pos.x + 6.0f, pos.y + 32.0f), ImVec2(pMax.x - 6.0f, pMax.y - 6.0f), true);
                    dl->AddText(nullptr, 0.0f, ImVec2(pos.x + 8.0f, pos.y + 34.0f), EditorTheme::ToCol32(pal.textPrimary), name.c_str(), nullptr, kTileW - 14.0f);
                    dl->PopClipRect();

                    if (ImGui::IsItemHovered()) {
                        if (isActiveLevel) {
                            ImGui::SetTooltip("%s (Active Level)", VFS::ToVirtual(path).c_str());
                        } else {
                            ImGui::SetTooltip("%s", VFS::ToVirtual(path).c_str());
                        }
                    }

                    ImGui::PopID();
                    colIdx = (colIdx + 1) % cols;
                };

                for (const auto& d : dirs) {
                    drawTile(d.path(), true, "Folder", IM_COL32(226, 178, 72, 255));
                }
                for (const auto& f : files) {
                    const AssetType type = AssetManager::ClassifyExtension(f.path());
                    const char* tag = "Asset";
                    ImU32 col = IM_COL32(150, 160, 175, 255);
                    if (type == AssetType::Level) {
                        tag = "Level";
                        col = EditorTheme::ToCol32(pal.accentPrimary);
                    } else if (type == AssetType::Mesh) {
                        tag = "StaticMesh";
                        col = IM_COL32(72, 198, 162, 255);
                    } else if (type == AssetType::Texture) {
                        tag = "Texture";
                        col = IM_COL32(224, 98, 92, 255);
                    } else if (type == AssetType::Shader) {
                        tag = "Shader";
                        col = IM_COL32(178, 118, 232, 255);
                    }
                    drawTile(f.path(), false, tag, col);
                }

                if (m_OpenDeleteConfirm) {
                    ImGui::OpenPopup("Delete Asset");
                    m_OpenDeleteConfirm = false;
                }

                if (ImGui::BeginPopupModal("Delete Asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                    const bool isActiveLvl = (!m_PendingDeletePath.empty() && m_PendingDeletePath == ctx.currentLevelPath);
                    ImGui::Text("Delete '%s' from disk?", m_PendingDeletePath.filename().string().c_str());
                    if (isActiveLvl) {
                        ImGui::TextColored(pal.warningText, "Warning: This is the currently open level.");
                    }
                    ImGui::Spacing();
                    ImGui::PushStyleColor(ImGuiCol_Button, pal.dangerBg);
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, pal.dangerHover);
                    if (ImGui::Button("Delete", ImVec2(110.0f, 0.0f))) {
                        std::error_code delEc;
                        std::filesystem::remove_all(m_PendingDeletePath, delEc);
                        if (delEc) {
                            RV_ERROR("Failed to delete '{}': {}", m_PendingDeletePath.string(), delEc.message());
                        } else {
                            RV_INFO("Deleted asset '{}'", VFS::ToVirtual(m_PendingDeletePath));
                            if (ctx.selectedAssetPath == m_PendingDeletePath) {
                                ctx.selectedAssetPath.clear();
                            }
                            AssetManager::Refresh();
                        }
                        m_PendingDeletePath.clear();
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::PopStyleColor(2);
                    ImGui::SameLine();
                    if (ImGui::Button("Cancel", ImVec2(110.0f, 0.0f))) {
                        m_PendingDeletePath.clear();
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::EndPopup();
                }

                ImGui::EndChild();
                ImGui::EndTable();
            }
        }
        ImGui::End();
    }

}
