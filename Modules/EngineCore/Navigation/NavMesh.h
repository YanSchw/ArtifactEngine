#pragma once
#include "Common/Array.h"
#include "Common/Types.h"
#include "Object/Struct.h"
#include <memory>
#include "NavMesh.gen.h"

struct NavMeshAgentParams {
    ARTIFACT_STRUCT();

    PROPERTY()
    float Radius = 0.5f;

    PROPERTY()
    float Height = 2.0f;

    PROPERTY(Range = (0, 60))
    float MaxSlope = 45.0f;

    PROPERTY()
    float StepHeight = 0.4f;
};

struct NavMeshBuildSettings {
    ARTIFACT_STRUCT();

    PROPERTY(Range = (0.02, 2))
    float VoxelSize = 0.15f;

    PROPERTY()
    float MinRegionArea = 2.0f;
};

class NavMesh {
public:
    struct Link {
        int32_t Polygon = -1;
        Vec3 From = Vec3(0.0f);
        Vec3 To = Vec3(0.0f);
    };

    struct Polygon {
        Array<int32_t> Vertices;
        Array<Link> Links;
        Vec3 Center = Vec3(0.0f);
        Vec3 Min = Vec3(0.0f);
        Vec3 Max = Vec3(0.0f);
    };

    NavMesh() = default;
    NavMesh(const NavMeshAgentParams& InAgent, float InVoxelSize, Array<Vec3> InVertices, const Array<Array<int32_t>>& InPolygons);

    static std::shared_ptr<NavMesh> FromObj(const String& InObj);
    String ToObj() const;

    bool IsEmpty() const { return m_Polygons.IsEmpty(); }
    const NavMeshAgentParams& GetAgent() const { return m_Agent; }
    float GetVoxelSize() const { return m_VoxelSize; }
    const Array<Vec3>& GetVertices() const { return m_Vertices; }
    const Array<Polygon>& GetPolygons() const { return m_Polygons; }

    int32_t FindNearestPolygon(const Vec3& InPosition, const Vec3& InSearchExtents, Vec3& OutNearest) const;
    bool FindPath(const Vec3& InFrom, const Vec3& InTo, int32_t InMaxWaypoints, Array<Vec3>& OutWaypoints) const;

private:
    void Build();
    void BuildLinks();
    void BuildGrid();
    Vec3 ClosestPointOnPolygon(int32_t InPolygon, const Vec3& InPosition) const;
    static Vec3 ClosestPointOnPortal(const Link& InLink, const Vec3& InFrom, const Vec3& InTo);
    bool FindCorridor(int32_t InStart, int32_t InEnd, const Vec3& InFrom, const Vec3& InTo, Array<int32_t>& OutCorridor) const;
    void StringPull(const Vec3& InFrom, const Vec3& InTo, const Array<int32_t>& InCorridor, int32_t InMaxWaypoints, Array<Vec3>& OutWaypoints) const;

    NavMeshAgentParams m_Agent;
    float m_VoxelSize = 0.15f;
    Array<Vec3> m_Vertices;
    Array<Polygon> m_Polygons;

    Vec2 m_GridOrigin = Vec2(0.0f);
    float m_GridCellSize = 1.0f;
    int32_t m_GridWidth = 0;
    int32_t m_GridDepth = 0;
    std::vector<std::vector<int32_t>> m_Grid;
};
