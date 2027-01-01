#pragma once
#include "Node3D.h"
#include "Navigation/NavMesh.h"
#include "NavMeshVolumeNode.gen.h"

class NavMeshData;
class Scene;
class StaticMeshNode;

class NavMeshVolumeNode : public Node3D {
public:
    ARTIFACT_CLASS();

    /** Voxelizes every static mesh inside the box. */
    FUNCTION(CallInEditor)
    void Bake();

    /** Up to InMaxWaypoints corners of the shortest path, ending at InTo or as close to it as the NavMesh reaches. */
    FUNCTION()
    Array<Vec3> Query(const Vec3& InFrom, const Vec3& InTo, int32_t InMaxWaypoints = 8) const;

    FUNCTION()
    bool SamplePosition(const Vec3& InPosition, float InMaxDistance, Vec3& OutPosition) const;

    FUNCTION(Pure)
    bool Contains(const Vec3& InWorldPosition) const;

    FUNCTION(Pure)
    Vec3 GetExtents() const { return m_Extents; }
    FUNCTION()
    void SetExtents(const Vec3& InExtents) { m_Extents = InExtents; }

    const NavMeshAgentParams& GetAgent() const { return m_Agent; }
    void SetAgent(const NavMeshAgentParams& InAgent) { m_Agent = InAgent; }
    void SetBuildSettings(const NavMeshBuildSettings& InSettings) { m_BuildSettings = InSettings; }
    const NavMesh* GetNavMesh() const;
    Mat4 GetNavMeshTransform() const;
    void DrawNavMesh(World* InWorld, const Color& InColor, float InThickness = 1.0f) const;

protected:
    virtual bool IncludesMesh(const StaticMeshNode& InMesh) const { (void)InMesh; return true; }

private:
    Scene* FindScene() const;
    NavMeshData* FindOrCreateNavMeshData(World* InWorld, Scene* InScene);

    PROPERTY()
    Vec3 m_Extents = Vec3(10.0f, 5.0f, 10.0f);

    PROPERTY()
    NavMeshAgentParams m_Agent;

    PROPERTY()
    NavMeshBuildSettings m_BuildSettings;

    PROPERTY()
    WeakObjectPtr<NavMeshData> m_NavMeshData;
};
