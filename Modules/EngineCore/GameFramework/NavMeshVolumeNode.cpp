#include "NavMeshVolumeNode.h"
#include "DebugDraw.h"
#include "SceneRootNode.h"
#include "StaticMeshNode.h"
#include "World.h"
#include "Assets/AssetManager.h"
#include "Assets/Mesh.h"
#include "Assets/NavMeshData.h"
#include "Assets/Scene.h"
#include "Core/EngineConfig.h"
#include "Core/Log.h"
#include "Navigation/NavMeshBuilder.h"
#include "Platform/FileIO.h"
#include "Serialization/Assets/MeshImporter.h"

#include <chrono>
#include <unordered_map>

static String NavMeshAssetName(const String& InNodeName) {
    String name = "NavMesh-";
    for (const char c : InNodeName) {
        name += (unsigned char)c < 32 || String("<>:\"/\\|?*").find(c) != String::npos ? '_' : c;
    }
    return name;
}

Scene* NavMeshVolumeNode::FindScene() const {
    for (Node* node = GetParent(); node; node = node->GetParent()) {
        if (SceneRootNode* root = node->As<SceneRootNode>()) {
            return root->GetScene();
        }
    }
    return nullptr;
}

Mat4 NavMeshVolumeNode::GetNavMeshTransform() const {
    return glm::translate(Mat4(1.0f), GetPosition()) * glm::mat4_cast(GetRotation());
}

bool NavMeshVolumeNode::Contains(const Vec3& InWorldPosition) const {
    const Vec3 local = Vec3(glm::inverse(GetNavMeshTransform()) * Vec4(InWorldPosition, 1.0f));
    return glm::all(glm::lessThanEqual(glm::abs(local), glm::abs(m_Extents * GetScale())));
}

void NavMeshVolumeNode::Bake() {
    if (EngineConfig::IsPackagedBuild()) {
        AE_ERROR("NavMeshes can only be baked in the editor");
        return;
    }
    Scene* scene = FindScene();
    World* world = GetWorld();
    if (!scene || !world) {
        AE_ERROR("'{0}' is not part of a scene, so its NavMesh has nowhere to be stored", GetName());
        return;
    }

    const auto started = std::chrono::steady_clock::now();
    const Vec3 halfExtents = glm::abs(m_Extents * GetScale());
    const float reach = glm::length(halfExtents);
    const Mat4 toLocal = glm::inverse(GetNavMeshTransform());

    std::unordered_map<Mesh*, ImportedMesh> imported;
    Array<Vec3> triangles;
    for (Node* node : world->GetAllNodes()) {
        StaticMeshNode* meshNode = node->As<StaticMeshNode>();
        Mesh* mesh = meshNode ? meshNode->GetMesh() : nullptr;
        if (!mesh || !IncludesMesh(*meshNode)) {
            continue;
        }

        const Mat4 transform = toLocal * meshNode->GetTransformMatrix();
        const Vec3 scale = glm::abs(meshNode->GetScale());
        const float radius = mesh->GetBoundsRadius() * glm::max(scale.x, glm::max(scale.y, scale.z));
        if (glm::length(Vec3(transform * Vec4(mesh->GetBoundsCenter(), 1.0f))) > reach + radius) {
            continue;
        }

        const auto [entry, inserted] = imported.try_emplace(mesh);
        if (inserted && !mesh->ImportSource(entry->second)) {
            AE_WARN("'{0}' is left out of the NavMesh, its mesh could not be imported", meshNode->GetName());
        }
        const ImportedMesh& source = entry->second;
        for (const uint32_t index : source.Indices) {
            triangles.Add(Vec3(transform * Vec4(source.Vertices[index].Position, 1.0f)));
        }
    }

    std::shared_ptr<NavMesh> navMesh = NavMeshBuilder::Build(triangles, halfExtents, m_Agent, m_BuildSettings);
    NavMeshData* data = FindOrCreateNavMeshData(world, scene);
    if (!data) {
        return;
    }
    data->SetNavMesh(navMesh);
    if (!AssetManager::Get().SaveAsset(data)) {
        return;
    }
    m_NavMeshData = data;
    MarkPropertyOverridden("m_NavMeshData");

    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    AE_INFO("Baked the NavMesh of '{0}': {1} triangles in, {2} polygons out, {3:.2f}s",
            GetName(), triangles.Size() / 3, navMesh->GetPolygons().Size(), seconds);
}

NavMeshData* NavMeshVolumeNode::FindOrCreateNavMeshData(World* InWorld, Scene* InScene) {
    NavMeshData* current = m_NavMeshData.Get();
    bool shared = false;
    for (Node* node : InWorld->GetAllNodes()) {
        NavMeshVolumeNode* volume = node->As<NavMeshVolumeNode>();
        shared |= volume && volume != this && volume->m_NavMeshData.Get() == current;
    }
    if (current && !shared) {
        return current;
    }

    AssetManager& assets = AssetManager::Get();
    const String scenePath = assets.GetAssetPath(InScene->GetId());
    if (scenePath.empty()) {
        AE_ERROR("Save the scene before baking '{0}'", GetName());
        return nullptr;
    }
    const String directory = Scene::GetResourceDirectory(scenePath);
    const String base = NavMeshAssetName(GetName());
    String name = base;
    for (int32_t suffix = 2; FileIO::FileExists(directory + "/" + name + ".asset"); suffix++) {
        name = base + std::to_string(suffix);
    }
    return Cast<NavMeshData>(assets.CreateAsset(NavMeshData::StaticClass(), directory, name));
}

const NavMesh* NavMeshVolumeNode::GetNavMesh() const {
    const NavMeshData* data = m_NavMeshData.Get();
    return data ? data->GetNavMesh() : nullptr;
}

Array<Vec3> NavMeshVolumeNode::Query(const Vec3& InFrom, const Vec3& InTo, int32_t InMaxWaypoints) const {
    Array<Vec3> waypoints;
    const NavMesh* navMesh = GetNavMesh();
    if (!navMesh) {
        return waypoints;
    }
    const Mat4 transform = GetNavMeshTransform();
    const Mat4 toLocal = glm::inverse(transform);
    navMesh->FindPath(Vec3(toLocal * Vec4(InFrom, 1.0f)), Vec3(toLocal * Vec4(InTo, 1.0f)), InMaxWaypoints, waypoints);
    for (Vec3& waypoint : waypoints) {
        waypoint = Vec3(transform * Vec4(waypoint, 1.0f));
    }
    return waypoints;
}

bool NavMeshVolumeNode::SamplePosition(const Vec3& InPosition, float InMaxDistance, Vec3& OutPosition) const {
    const NavMesh* navMesh = GetNavMesh();
    if (!navMesh) {
        return false;
    }
    const Mat4 transform = GetNavMeshTransform();
    const Vec3 local = Vec3(glm::inverse(transform) * Vec4(InPosition, 1.0f));
    Vec3 nearest;
    if (navMesh->FindNearestPolygon(local, Vec3(InMaxDistance), nearest) < 0 || glm::distance(nearest, local) > InMaxDistance) {
        return false;
    }
    OutPosition = Vec3(transform * Vec4(nearest, 1.0f));
    return true;
}

void NavMeshVolumeNode::DrawNavMesh(World* InWorld, const Color& InColor, float InThickness) const {
    const NavMesh* navMesh = GetNavMesh();
    if (!navMesh) {
        return;
    }
    const Mat4 transform = glm::translate(GetNavMeshTransform(), Vec3(0.0f, 0.03f, 0.0f));
    const Array<Vec3>& vertices = navMesh->GetVertices();
    for (const NavMesh::Polygon& polygon : navMesh->GetPolygons()) {
        for (int32_t i = 0; i < polygon.Vertices.Size(); i++) {
            const Vec3 from = Vec3(transform * Vec4(vertices[polygon.Vertices[i]], 1.0f));
            const Vec3 to = Vec3(transform * Vec4(vertices[polygon.Vertices[(i + 1) % polygon.Vertices.Size()]], 1.0f));
            DebugDraw::Line(InWorld, from, to, InColor, InThickness);
        }
    }
}
