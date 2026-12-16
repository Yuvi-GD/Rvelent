#include "Scene_EnTT/SceneSerializer.h"
#include "Kernel/Diagnostics/Log.h"
#include "Scene_EnTT/Components.h"
#include "Scene_EnTT/Scene.h"

#include <fstream>
#include <sstream>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>

namespace Rvelent {

    namespace {
        nlohmann::json Vec3ToJson(const glm::vec3& v) {
            return nlohmann::json::array({v.x, v.y, v.z});
        }

        nlohmann::json Vec4ToJson(const glm::vec4& v) {
            return nlohmann::json::array({v.x, v.y, v.z, v.w});
        }

        glm::vec3 JsonToVec3(const nlohmann::json& j, glm::vec3 fallback = glm::vec3(0.0f)) {
            if (!j.is_array() || j.size() != 3) return fallback;
            return {j[0].get<float>(), j[1].get<float>(), j[2].get<float>()};
        }

        glm::vec4 JsonToVec4(const nlohmann::json& j, glm::vec4 fallback = glm::vec4(1.0f)) {
            if (!j.is_array() || j.size() != 4) return fallback;
            return {j[0].get<float>(), j[1].get<float>(), j[2].get<float>(), j[3].get<float>()};
        }
    }

    void SceneSerializer::BuildFromTemplate(Scene& scene, LevelTemplateKind kind, std::string_view rootName) {
        auto& reg = scene.GetRegistry();
        reg.clear();

        const auto root = scene.EnsureSceneRoot(rootName);
        auto& settings = reg.get<SceneSettingsComponent>(root);

        if (kind == LevelTemplateKind::Blank) {
            settings.description = "Blank empty scene";
            auto cam = scene.CreateEntity("Main Camera");
            reg.get<TransformComponent>(cam).position = {0.0f, -5.5f, 2.2f};
            reg.get<TransformComponent>(cam).rotationEuler = {-12.0f, 0.0f, 90.0f};
            reg.emplace<CameraComponent>(cam);
            return;
        }

        auto cam = scene.CreateEntity("Main Camera");
        reg.get<TransformComponent>(cam).position = {0.0f, -6.2f, 2.8f};
        reg.get<TransformComponent>(cam).rotationEuler = {-16.0f, 0.0f, 90.0f};
        reg.emplace<CameraComponent>(cam);

        auto sun = scene.CreateEntity("Directional Light");
        reg.get<TransformComponent>(sun).rotationEuler = {32.0f, 0.0f, 40.0f};
        auto& lt = reg.emplace<LightComponent>(sun);
        lt.color = {1.0f, 0.96f, 0.90f};
        lt.intensity = 1.45f;

        auto floor = scene.CreateEntity("Floor");
        auto& floorTr = reg.get<TransformComponent>(floor);
        floorTr.position = {0.0f, 0.0f, -0.125f};
        floorTr.scale = {10.0f, 10.0f, 0.25f};
        reg.emplace<MeshComponent>(floor, std::string{"engine://Meshes/Cube.rmesh"}, MeshType::Static, glm::vec4{0.30f, 0.32f, 0.35f, 1.0f});

        if (kind == LevelTemplateKind::BasicLit) {
            settings.description = "Basic lit scene with sky, directional light, and floor";
            return;
        }

        settings.skyClearColor = {0.105f, 0.135f, 0.185f};
        settings.description = "Basic Scene with sky atmosphere, floor platform, and sample meshes";

        auto hero = scene.CreateEntity("Sphere");
        reg.get<TransformComponent>(hero).position = {0.0f, 0.0f, 0.85f};
        reg.emplace<MeshComponent>(hero, std::string{"engine://Meshes/Sphere.rmesh"}, MeshType::Static, glm::vec4{0.22f, 0.64f, 0.96f, 1.0f});

        auto accent = scene.CreateEntity("Cube");
        reg.get<TransformComponent>(accent).position = {2.1f, 0.4f, 0.55f};
        reg.get<TransformComponent>(accent).scale = {0.75f, 0.75f, 0.75f};
        reg.emplace<MeshComponent>(accent, std::string{"engine://Meshes/Cube.rmesh"}, MeshType::Static, glm::vec4{0.92f, 0.48f, 0.28f, 1.0f});
        reg.emplace<RotatorComponent>(accent, glm::vec3{0.0f, 0.0f, 30.0f}, true);
    }

    std::string SceneSerializer::SerializeToString(const Scene& scene) {
        nlohmann::json root;
        root["version"] = 2;
        root["entities"] = nlohmann::json::array();

        const auto& reg = scene.GetRegistry();
        auto view = reg.view<TagComponent>();

        std::vector<entt::entity> ordered;
        std::unordered_map<entt::entity, int> indexMap;
        for (auto it = view.rbegin(); it != view.rend(); ++it) {
            indexMap[*it] = static_cast<int>(ordered.size());
            ordered.push_back(*it);
        }

        for (size_t i = 0; i < ordered.size(); ++i) {
            const entt::entity e = ordered[i];
            nlohmann::json entJson;
            entJson["tag"] = view.get<TagComponent>(e).tag;

            int parentIdx = -1;
            if (const auto* hier = reg.try_get<HierarchyComponent>(e); hier && hier->parent != entt::null) {
                if (const auto found = indexMap.find(hier->parent); found != indexMap.end()) {
                    parentIdx = found->second;
                }
            }
            if (parentIdx >= 0) {
                entJson["parentIndex"] = parentIdx;
            }

            if (const auto* sc = reg.try_get<SceneSettingsComponent>(e)) {
                entJson["sceneSettings"] = {
                    {"controllerName", sc->controllerName},
                    {"skyClearColor", Vec3ToJson(sc->skyClearColor)},
                    {"gravity", Vec3ToJson(sc->gravity)},
                    {"description", sc->description}
                };
            }

            if (const auto* tr = reg.try_get<TransformComponent>(e)) {
                entJson["transform"] = {
                    {"position", Vec3ToJson(tr->position)},
                    {"rotation", Vec3ToJson(tr->rotationEuler)},
                    {"scale", Vec3ToJson(tr->scale)}
                };
            }

            if (const auto* cam = reg.try_get<CameraComponent>(e)) {
                entJson["camera"] = {
                    {"fov", cam->fovDegrees},
                    {"near", cam->nearClip},
                    {"far", cam->farClip},
                    {"primary", cam->primary}
                };
            }

            if (const auto* lt = reg.try_get<LightComponent>(e)) {
                entJson["light"] = {
                    {"type", static_cast<int>(lt->type)},
                    {"color", Vec3ToJson(lt->color)},
                    {"intensity", lt->intensity},
                    {"range", lt->range}
                };
            }

            if (const auto* mesh = reg.try_get<MeshComponent>(e)) {
                entJson["mesh"] = {
                    {"type", static_cast<int>(mesh->type)},
                    {"color", Vec4ToJson(mesh->color)},
                    {"metallic", mesh->metallic},
                    {"roughness", mesh->roughness},
                    {"assetPath", mesh->assetPath},
                    {"visible", mesh->visible}
                };
            }

            if (const auto* rot = reg.try_get<RotatorComponent>(e)) {
                entJson["rotator"] = {
                    {"angularVelocity", Vec3ToJson(rot->angularVelocityDeg)},
                    {"enabled", rot->enabled}
                };
            }

            if (const auto* rb = reg.try_get<RigidBodyComponent>(e)) {
                entJson["rigidBody"] = {
                    {"motionType", rb->motionType},
                    {"mass", rb->mass},
                    {"friction", rb->friction},
                    {"restitution", rb->restitution},
                    {"linearDamping", rb->linearDamping},
                    {"angularDamping", rb->angularDamping},
                    {"centerOfMassOffset", Vec3ToJson(rb->centerOfMassOffset)}
                };
            }

            if (const auto* col = reg.try_get<ColliderComponent>(e)) {
                entJson["collider"] = {
                    {"shapeType", col->shapeType},
                    {"halfExtents", Vec3ToJson(col->halfExtents)},
                    {"radius", col->radius},
                    {"halfHeight", col->halfHeight},
                    {"isSensor", col->isSensor}
                };
            }

            root["entities"].push_back(std::move(entJson));
        }

        return root.dump(2);
    }

    bool SceneSerializer::DeserializeFromString(Scene& scene, const std::string& jsonText) {
        nlohmann::json root;
        try {
            root = nlohmann::json::parse(jsonText);
        } catch (const std::exception& ex) {
            RV_CORE_ERROR("Scene parse error: {}", ex.what());
            return false;
        }

        if (!root.contains("entities") || !root["entities"].is_array()) {
            return false;
        }

        auto& reg = scene.GetRegistry();
        reg.clear();

        std::vector<entt::entity> created;
        created.reserve(root["entities"].size());

        for (const auto& entJson : root["entities"]) {
            const std::string tag = entJson.value("tag", "Entity");
            const entt::entity e = scene.CreateEntity(tag);
            created.push_back(e);

            if (entJson.contains("sceneSettings")) {
                const auto& s = entJson["sceneSettings"];
                auto& sc = reg.emplace<SceneSettingsComponent>(e);
                sc.controllerName = s.value("controllerName", "DefaultSceneController");
                sc.skyClearColor = JsonToVec3(s.value("skyClearColor", nlohmann::json{}), {0.085f, 0.095f, 0.125f});
                sc.gravity = JsonToVec3(s.value("gravity", nlohmann::json{}), {0.0f, 0.0f, -9.81f});
                sc.description = s.value("description", "");
            }

            if (entJson.contains("transform")) {
                const auto& t = entJson["transform"];
                auto& tr = reg.get<TransformComponent>(e);
                tr.position = JsonToVec3(t.value("position", nlohmann::json{}), {0.0f, 0.0f, 0.0f});
                tr.rotationEuler = JsonToVec3(t.value("rotation", nlohmann::json{}), {0.0f, 0.0f, 0.0f});
                tr.scale = JsonToVec3(t.value("scale", nlohmann::json{}), {1.0f, 1.0f, 1.0f});
            }

            if (entJson.contains("camera")) {
                const auto& c = entJson["camera"];
                auto& cam = reg.emplace<CameraComponent>(e);
                cam.fovDegrees = c.value("fov", 45.0f);
                cam.nearClip = c.value("near", 0.1f);
                cam.farClip = c.value("far", 200.0f);
                cam.primary = c.value("primary", true);
            }

            if (entJson.contains("light")) {
                const auto& l = entJson["light"];
                auto& lt = reg.emplace<LightComponent>(e);
                lt.type = static_cast<LightComponent::Type>(l.value("type", 0));
                lt.color = JsonToVec3(l.value("color", nlohmann::json{}), {1.0f, 0.96f, 0.90f});
                lt.intensity = l.value("intensity", 1.2f);
                lt.range = l.value("range", 15.0f);
            }

            if (entJson.contains("mesh")) {
                const auto& m = entJson["mesh"];
                auto& mesh = reg.emplace<MeshComponent>(e);
                mesh.type = static_cast<MeshType>(m.value("type", 0));
                mesh.color = JsonToVec4(m.value("color", nlohmann::json{}), {0.20f, 0.62f, 0.96f, 1.0f});
                mesh.metallic = m.value("metallic", 0.05f);
                mesh.roughness = m.value("roughness", 0.55f);
                mesh.assetPath = m.value("assetPath", "");
                if (mesh.assetPath.empty() && m.contains("preset")) {
                    constexpr const char* kLegacyPresetPaths[] = {
                        "engine://Meshes/Cube.rmesh",
                        "engine://Meshes/Sphere.rmesh",
                        "engine://Meshes/Torus.rmesh",
                        "engine://Meshes/Cone.rmesh",
                        "engine://Meshes/Plane.rmesh"
                    };
                    const int pIdx = m.value("preset", 0);
                    if (pIdx >= 0 && pIdx < 5) {
                        mesh.assetPath = kLegacyPresetPaths[pIdx];
                    }
                }
                mesh.visible = m.value("visible", true);
            }

            if (entJson.contains("rotator")) {
                const auto& r = entJson["rotator"];
                auto& rot = reg.emplace<RotatorComponent>(e);
                rot.angularVelocityDeg = JsonToVec3(r.value("angularVelocity", nlohmann::json{}), {0.0f, 45.0f, 0.0f});
                rot.enabled = r.value("enabled", true);
            }

            if (entJson.contains("rigidBody")) {
                const auto& r = entJson["rigidBody"];
                auto& rb = reg.emplace<RigidBodyComponent>(e);
                rb.motionType = r.value("motionType", 2);
                rb.mass = r.value("mass", 1.0f);
                rb.friction = r.value("friction", 0.6f);
                rb.restitution = r.value("restitution", 0.0f);
                rb.linearDamping = r.value("linearDamping", 0.0f);
                rb.angularDamping = r.value("angularDamping", 0.0f);
                rb.centerOfMassOffset = JsonToVec3(r.value("centerOfMassOffset", nlohmann::json{}), {0.0f, 0.0f, 0.0f});
            }

            if (entJson.contains("collider")) {
                const auto& c = entJson["collider"];
                auto& col = reg.emplace<ColliderComponent>(e);
                col.shapeType = c.value("shapeType", 0);
                col.halfExtents = JsonToVec3(c.value("halfExtents", nlohmann::json{}), {0.5f, 0.5f, 0.5f});
                col.radius = c.value("radius", 0.5f);
                col.halfHeight = c.value("halfHeight", 0.5f);
                col.isSensor = c.value("isSensor", false);
            }
        }

        for (size_t i = 0; i < root["entities"].size() && i < created.size(); ++i) {
            const int parentIdx = root["entities"][i].value("parentIndex", -1);
            if (parentIdx >= 0 && static_cast<size_t>(parentIdx) < created.size()) {
                scene.SetParent(created[i], created[static_cast<size_t>(parentIdx)]);
            }
        }

        scene.EnsureSceneRoot("Scene Root");
        return true;
    }

    Result<void> SceneSerializer::SaveToFile(const Scene& scene, const std::filesystem::path& path) {
        std::error_code ec;
        if (path.has_parent_path()) {
            std::filesystem::create_directories(path.parent_path(), ec);
        }

        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if (!out) {
            return std::unexpected(Error{"Failed to open level file for writing: " + path.string()});
        }

        out << SerializeToString(scene);
        RV_CORE_INFO("Saved level to {}", path.string());
        return {};
    }

    Result<void> SceneSerializer::LoadFromFile(Scene& scene, const std::filesystem::path& path) {
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            return std::unexpected(Error{"Failed to open level file: " + path.string()});
        }

        std::ostringstream ss;
        ss << in.rdbuf();
        if (!DeserializeFromString(scene, ss.str())) {
            return std::unexpected(Error{"Invalid level format in: " + path.string()});
        }

        RV_CORE_INFO("Loaded level from {}", path.string());
        return {};
    }

}
