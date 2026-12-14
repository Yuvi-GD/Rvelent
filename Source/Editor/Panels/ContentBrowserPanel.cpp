#include "Editor/Panels/ContentBrowserPanel.h"

#include <algorithm>
#include <vector>
#include <imgui.h>

#include "Editor/Core/EditorContext.h"
#include "Editor/Core/EditorTheme.h"
#include "Editor/Core/EditorWidgets.h"
#include "Runtime/Core/Events/Events.h"
#include "Runtime/Core/IO/VFS.h"
#include "Runtime/Engine/Assets/AssetManager.h"
#include "Runtime/Engine/Core/RvelentEngine.h"
#include "Runtime/Engine/Project/Project.h"
#include "Runtime/Engine/Scene/Components.h"
#include "Runtime/Engine/Scene/Scene.h"

namespace Rvelent {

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
            ctx.contentCurrentDir = dir;
            ctx.selectedAssetPath.clear();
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

        if (ImGui::Begin("Content Browser", &m_Open)) {
            if (ctx.contentCurrentDir.empty() || !std::filesystem::exists(ctx.contentCurrentDir)) {
                ctx.contentActiveRoot = VFS::GetContentRoot();
                ctx.contentCurrentDir = ctx.contentActiveRoot;
            }

            if (EditorWidgets::GreenAddButton("+ Add")) {
                ImGui::OpenPopup("ContentAddPopup");
            }

            if (ImGui::BeginPopup("ContentAddPopup")) {
                if (ImGui::MenuItem("New Folder...")) {
                    ctx.openNewFolderModal = true;
                }
                if (ImGui::MenuItem("Level...")) {
                    ctx.openNewLevelModal = true;
                }
                if (ImGui::MenuItem("Import Asset...") && ctx.importAssetDialogFn) {
                    ctx.importAssetDialogFn(ctx.contentCurrentDir, {});
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Refresh")) {
                    AssetManager::Refresh();
                }
                ImGui::EndPopup();
            }

            ImGui::SameLine();
            if (ImGui::Button("Import") && ctx.importAssetDialogFn) {
                ctx.importAssetDialogFn(ctx.contentCurrentDir, {});
            }

            ImGui::SameLine();
            if (ImGui::Button("Save All") && ctx.saveLevelFn) {
                ctx.saveLevelFn();
            }

            ImGui::SameLine();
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

            const bool atMountRoot = (ctx.contentCurrentDir == owningRoot);
            if (atMountRoot) ImGui::BeginDisabled();
            if (ImGui::Button("Up")) {
                ctx.contentCurrentDir = ctx.contentCurrentDir.parent_path();
                ctx.selectedAssetPath.clear();
            }
            if (atMountRoot) ImGui::EndDisabled();

            ImGui::SameLine();
            {
                std::error_code ec;
                const std::filesystem::path rel = std::filesystem::relative(ctx.contentCurrentDir, owningRoot, ec);
                if (ImGui::Button(owningLabel.c_str())) {
                    ctx.contentCurrentDir = owningRoot;
                    ctx.selectedAssetPath.clear();
                }
                if (!ec && rel != "." && !rel.generic_string().starts_with("..")) {
                    std::filesystem::path accum = owningRoot;
                    for (const auto& part : rel) {
                        accum /= part;
                        ImGui::SameLine(0.0f, 3.0f);
                        ImGui::TextDisabled(">");
                        ImGui::SameLine(0.0f, 3.0f);
                        if (ImGui::Button(part.string().c_str())) {
                            ctx.contentCurrentDir = accum;
                            ctx.selectedAssetPath.clear();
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

                if (ImGui::BeginPopupContextWindow("ContentEmptyContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
                    if (ImGui::MenuItem("New Folder...")) {
                        ctx.openNewFolderModal = true;
                    }
                    if (ImGui::MenuItem("New Level...")) {
                        ctx.openNewLevelModal = true;
                    }
                    if (ImGui::MenuItem("Import Asset...") && ctx.importAssetDialogFn) {
                        ctx.importAssetDialogFn(ctx.contentCurrentDir, {});
                    }
                    ImGui::Separator();
                    if (ImGui::MenuItem("Refresh")) {
                        AssetManager::Refresh();
                    }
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

                constexpr float kTileW = 104.0f;
                constexpr float kTileH = 82.0f;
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
                    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                        if (isDir) {
                            ctx.contentCurrentDir = path;
                            ctx.selectedAssetPath.clear();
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
                                ctx.engine->GetEventBus().Trigger(EntitySelectedEvent{spawned});
                            }
                        }
                    }

                    ImDrawList* dl = ImGui::GetWindowDrawList();
                    const ImVec2 pMax(pos.x + kTileW, pos.y + kTileH);
                    const ImU32 bgCol = isSelected ? IM_COL32(36, 68, 108, 255)
                                      : (hovered ? IM_COL32(44, 48, 56, 255) : IM_COL32(31, 33, 38, 255));
                    const ImU32 borderCol = isSelected ? IM_COL32(56, 156, 255, 255)
                                          : (isActiveLevel ? IM_COL32(52, 168, 112, 255) : IM_COL32(55, 58, 66, 255));
                    dl->AddRectFilled(pos, pMax, bgCol, 4.0f);
                    dl->AddRectFilled(pos, ImVec2(pMax.x, pos.y + 4.0f), stripCol, 4.0f, ImDrawFlags_RoundCornersTop);
                    dl->AddRect(pos, pMax, borderCol, 4.0f);

                    dl->AddText(ImVec2(pos.x + 8.0f, pos.y + 12.0f), stripCol, kindTag);
                    if (isActiveLevel) {
                        dl->AddText(ImVec2(pMax.x - 42.0f, pos.y + 12.0f), IM_COL32(84, 212, 138, 255), "ACTIVE");
                    }
                    dl->PushClipRect(ImVec2(pos.x + 6.0f, pos.y + 34.0f), ImVec2(pMax.x - 6.0f, pMax.y - 6.0f), true);
                    dl->AddText(nullptr, 0.0f, ImVec2(pos.x + 8.0f, pos.y + 36.0f), IM_COL32(230, 234, 240, 255), name.c_str(), nullptr, kTileW - 14.0f);
                    dl->PopClipRect();

                    if (ImGui::IsItemHovered()) {
                        ImGui::SetTooltip("%s", VFS::ToVirtual(path).c_str());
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
                        col = IM_COL32(56, 162, 250, 255);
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

                ImGui::EndChild();
                ImGui::EndTable();
            }
        }
        ImGui::End();
    }

}
