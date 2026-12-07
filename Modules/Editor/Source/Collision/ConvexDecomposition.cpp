#include "ConvexDecomposition.h"
#include "ConvexHullBuilder.h"
#include <algorithm>
#include <cfloat>

namespace ConvexDecomposition {

    static constexpr int32_t s_VoxelResolution = 64;
    static constexpr int32_t s_MaxEvaluationPoints = 512;
    static constexpr int32_t s_EvaluationHullVertices = 256;
    static constexpr float s_MinRelativeConcavity = 0.05f;

    struct VoxelBox {
        glm::ivec3 Min = glm::ivec3(0);
        glm::ivec3 Max = glm::ivec3(0);
    };

    class SolidVolume {
    public:
        SolidVolume(const Array<Vec3>& InTriangles) {
            Vec3 min(FLT_MAX);
            Vec3 max(-FLT_MAX);
            for (const Vec3& point : InTriangles) {
                min = glm::min(min, point);
                max = glm::max(max, point);
            }
            const Vec3 extent = max - min;
            m_VoxelSize = glm::max(glm::max(extent.x, glm::max(extent.y, extent.z)) / (float)s_VoxelResolution, FLT_EPSILON);
            m_Origin = min - Vec3(m_VoxelSize * 0.5f);
            m_Size = glm::ivec3(glm::ceil(extent / m_VoxelSize)) + 1;

            Fill(Voxelize(InTriangles));
        }

        VoxelBox GetBounds() const { return { glm::ivec3(0), m_Size }; }
        float GetBoundary(int32_t InAxis, int32_t InIndex) const { return m_Origin[InAxis] + (float)InIndex * m_VoxelSize; }

        float GetVolume(const VoxelBox& InBox) const {
            const glm::ivec3& a = InBox.Min;
            const glm::ivec3& b = InBox.Max;
            const int64_t count = Sum(b.x, b.y, b.z) - Sum(a.x, b.y, b.z) - Sum(b.x, a.y, b.z) - Sum(b.x, b.y, a.z)
                                + Sum(a.x, a.y, b.z) + Sum(a.x, b.y, a.z) + Sum(b.x, a.y, a.z) - Sum(a.x, a.y, a.z);
            return (float)count * m_VoxelSize * m_VoxelSize * m_VoxelSize;
        }

    private:
        Array<Array<float>> Voxelize(const Array<Vec3>& InTriangles) const {
            Array<Array<float>> columns;
            columns.Resize((size_t)m_Size.y * m_Size.z);
            const Vec2 jitter = Vec2(0.0137f, 0.0291f) * m_VoxelSize;

            for (int32_t i = 0; i + 2 < InTriangles.Size(); i += 3) {
                const Vec3& a = InTriangles[i];
                const Vec3& b = InTriangles[i + 1];
                const Vec3& c = InTriangles[i + 2];
                const Vec2 a2(a.y, a.z), b2(b.y, b.z), c2(c.y, c.z);
                const float area = Cross(b2 - a2, c2 - a2);
                if (glm::abs(area) <= FLT_EPSILON) {
                    continue;
                }

                const Vec2 rayOrigin = Vec2(m_Origin.y, m_Origin.z) + jitter;
                const Vec2 low = (glm::min(a2, glm::min(b2, c2)) - rayOrigin) / m_VoxelSize - 0.5f;
                const Vec2 high = (glm::max(a2, glm::max(b2, c2)) - rayOrigin) / m_VoxelSize - 0.5f;
                for (int32_t z = glm::max((int32_t)glm::ceil(low.y), 0); z <= glm::min((int32_t)glm::floor(high.y), m_Size.z - 1); z++) {
                    for (int32_t y = glm::max((int32_t)glm::ceil(low.x), 0); y <= glm::min((int32_t)glm::floor(high.x), m_Size.y - 1); y++) {
                        const Vec2 ray = rayOrigin + (Vec2((float)y, (float)z) + 0.5f) * m_VoxelSize;
                        const float u = Cross(b2 - ray, c2 - ray) / area;
                        const float v = Cross(c2 - ray, a2 - ray) / area;
                        const float w = 1.0f - u - v;
                        if (u >= 0.0f && v >= 0.0f && w >= 0.0f) {
                            columns[y + z * m_Size.y].Add(u * a.x + v * b.x + w * c.x);
                        }
                    }
                }
            }
            return columns;
        }

        void Fill(Array<Array<float>>&& InColumns) {
            m_Prefix.Resize((size_t)(m_Size.x + 1) * (m_Size.y + 1) * (m_Size.z + 1));
            Array<uint8_t> inside;
            inside.Resize((size_t)m_Size.x);

            for (int32_t z = 0; z < m_Size.z; z++) {
                for (int32_t y = 0; y < m_Size.y; y++) {
                    std::fill(inside.begin(), inside.end(), 0);
                    std::vector<float>& hits = InColumns[y + z * m_Size.y].GetData();
                    if (hits.size() % 2 == 0) {
                        std::sort(hits.begin(), hits.end());
                        for (size_t i = 0; i + 1 < hits.size(); i += 2) {
                            const int32_t from = glm::max((int32_t)glm::ceil((hits[i] - m_Origin.x) / m_VoxelSize - 0.5f), 0);
                            const int32_t to = glm::min((int32_t)glm::floor((hits[i + 1] - m_Origin.x) / m_VoxelSize - 0.5f), m_Size.x - 1);
                            for (int32_t x = from; x <= to; x++) {
                                inside[x] = 1;
                            }
                        }
                    }
                    for (int32_t x = 0; x < m_Size.x; x++) {
                        Prefix(x + 1, y + 1, z + 1) = inside[x] + Prefix(x, y + 1, z + 1) + Prefix(x + 1, y, z + 1) + Prefix(x + 1, y + 1, z)
                                                    - Prefix(x, y, z + 1) - Prefix(x, y + 1, z) - Prefix(x + 1, y, z) + Prefix(x, y, z);
                    }
                }
            }
        }

        static float Cross(const Vec2& InA, const Vec2& InB) { return InA.x * InB.y - InA.y * InB.x; }

        int64_t& Prefix(int32_t InX, int32_t InY, int32_t InZ) {
            return m_Prefix[(InX * (m_Size.y + 1) + InY) * (m_Size.z + 1) + InZ];
        }

        int64_t Sum(int32_t InX, int32_t InY, int32_t InZ) const {
            return m_Prefix[(InX * (m_Size.y + 1) + InY) * (m_Size.z + 1) + InZ];
        }

        Vec3 m_Origin = Vec3(0.0f);
        float m_VoxelSize = 1.0f;
        glm::ivec3 m_Size = glm::ivec3(1);
        Array<int64_t> m_Prefix;
    };

    struct SplitPlane {
        int32_t Axis = 0;
        int32_t Index = 0;
        float Position = 0.0f;

        float Distance(const Vec3& InPoint) const { return InPoint[Axis] - Position; }
    };

    struct Piece {
        Array<Vec3> Triangles;
        VoxelBox Region;
        float Concavity = 0.0f;
    };

    static Array<Vec3> UniquePoints(const Array<Vec3>& InPoints) {
        std::vector<Vec3> points = InPoints.GetData();
        std::sort(points.begin(), points.end(), [](const Vec3& InA, const Vec3& InB) {
            return InA.x != InB.x ? InA.x < InB.x : InA.y != InB.y ? InA.y < InB.y : InA.z < InB.z;
        });
        points.erase(std::unique(points.begin(), points.end()), points.end());
        return Array<Vec3>(points);
    }

    static Array<Vec3> Subsample(const Array<Vec3>& InPoints) {
        if (InPoints.Size() <= s_MaxEvaluationPoints) {
            return InPoints;
        }
        Array<Vec3> sampled;
        const float stride = (float)InPoints.Size() / (float)s_MaxEvaluationPoints;
        for (int32_t i = 0; i < s_MaxEvaluationPoints; i++) {
            sampled.Add(InPoints[(int32_t)((float)i * stride)]);
        }
        return sampled;
    }

    static float HullVolume(const Array<Vec3>& InPoints) {
        ConvexCollider hull;
        return ConvexHullBuilder::Build(InPoints, s_EvaluationHullVertices, hull) ? ConvexHullBuilder::ComputeVolume(hull) : 0.0f;
    }

    static Vec3 Intersect(const Vec3& InA, const Vec3& InB, float InDistanceA, float InDistanceB) {
        return InA + (InB - InA) * (InDistanceA / (InDistanceA - InDistanceB));
    }

    static bool Crosses(float InDistanceA, float InDistanceB) {
        return (InDistanceA < 0.0f && InDistanceB > 0.0f) || (InDistanceA > 0.0f && InDistanceB < 0.0f);
    }

    static void SplitRegion(const VoxelBox& InRegion, const SplitPlane& InPlane, VoxelBox& OutBelow, VoxelBox& OutAbove) {
        OutBelow = InRegion;
        OutAbove = InRegion;
        OutBelow.Max[InPlane.Axis] = InPlane.Index;
        OutAbove.Min[InPlane.Axis] = InPlane.Index;
    }

    static float EvaluateSplit(const Piece& InPiece, const Array<Vec3>& InSample, const SolidVolume& InSolid, const SplitPlane& InPlane) {
        Array<Vec3> below;
        Array<Vec3> above;
        for (const Vec3& point : InSample) {
            const float distance = InPlane.Distance(point);
            if (distance <= 0.0f) below.Add(point);
            if (distance >= 0.0f) above.Add(point);
        }

        Array<Vec3> cut;
        for (int32_t i = 0; i + 2 < InPiece.Triangles.Size(); i += 3) {
            for (int32_t edge = 0; edge < 3; edge++) {
                const Vec3& a = InPiece.Triangles[i + edge];
                const Vec3& b = InPiece.Triangles[i + (edge + 1) % 3];
                const float distanceA = InPlane.Distance(a);
                const float distanceB = InPlane.Distance(b);
                if (Crosses(distanceA, distanceB)) {
                    cut.Add(Intersect(a, b, distanceA, distanceB));
                }
            }
        }
        cut = Subsample(UniquePoints(cut));
        below += cut;
        above += cut;

        VoxelBox belowRegion;
        VoxelBox aboveRegion;
        SplitRegion(InPiece.Region, InPlane, belowRegion, aboveRegion);
        return HullVolume(below) - InSolid.GetVolume(belowRegion) + HullVolume(above) - InSolid.GetVolume(aboveRegion);
    }

    static void MeasureConcavity(Piece& OutPiece, const SolidVolume& InSolid) {
        OutPiece.Concavity = HullVolume(Subsample(UniquePoints(OutPiece.Triangles))) - InSolid.GetVolume(OutPiece.Region);
    }

    static bool FindBestSplit(const Piece& InPiece, const SolidVolume& InSolid, int32_t InPrecision, SplitPlane& OutPlane) {
        const Array<Vec3> sample = Subsample(UniquePoints(InPiece.Triangles));
        float best = FLT_MAX;
        for (int32_t axis = 0; axis < 3; axis++) {
            const int32_t from = InPiece.Region.Min[axis];
            const int32_t span = InPiece.Region.Max[axis] - from;
            const int32_t steps = glm::min(InPrecision, span - 1);
            for (int32_t i = 1; i <= steps; i++) {
                SplitPlane plane;
                plane.Axis = axis;
                plane.Index = from + span * i / (steps + 1);
                plane.Position = InSolid.GetBoundary(axis, plane.Index);
                const float concavity = EvaluateSplit(InPiece, sample, InSolid, plane);
                if (concavity < best) {
                    best = concavity;
                    OutPlane = plane;
                }
            }
        }
        return best < FLT_MAX;
    }

    static void AddFan(const Array<Vec3>& InPolygon, Array<Vec3>& OutTriangles) {
        for (int32_t i = 1; i + 1 < InPolygon.Size(); i++) {
            OutTriangles.Add(InPolygon[0]);
            OutTriangles.Add(InPolygon[i]);
            OutTriangles.Add(InPolygon[i + 1]);
        }
    }

    static void Split(const Piece& InPiece, const SplitPlane& InPlane, Piece& OutBelow, Piece& OutAbove) {
        SplitRegion(InPiece.Region, InPlane, OutBelow.Region, OutAbove.Region);
        for (int32_t i = 0; i + 2 < InPiece.Triangles.Size(); i += 3) {
            Array<Vec3> below;
            Array<Vec3> above;
            for (int32_t edge = 0; edge < 3; edge++) {
                const Vec3& a = InPiece.Triangles[i + edge];
                const Vec3& b = InPiece.Triangles[i + (edge + 1) % 3];
                const float distanceA = InPlane.Distance(a);
                const float distanceB = InPlane.Distance(b);
                if (distanceA <= 0.0f) below.Add(a);
                if (distanceA >= 0.0f) above.Add(a);
                if (Crosses(distanceA, distanceB)) {
                    const Vec3 point = Intersect(a, b, distanceA, distanceB);
                    below.Add(point);
                    above.Add(point);
                }
            }
            AddFan(below, OutBelow.Triangles);
            AddFan(above, OutAbove.Triangles);
        }
    }

    Array<ConvexCollider> Decompose(const Array<Vec3>& InPositions, const Array<uint32_t>& InIndices, const ConvexDecompositionSettings& InSettings) {
        Piece root;
        for (uint32_t index : InIndices) {
            root.Triangles.Add(InPositions[(int32_t)index]);
        }
        if (root.Triangles.IsEmpty()) {
            return {};
        }

        Array<Piece> pieces;
        if (InSettings.HullCount > 1) {
            const SolidVolume solid(root.Triangles);
            root.Region = solid.GetBounds();
            MeasureConcavity(root, solid);
            const float minConcavity = s_MinRelativeConcavity * glm::max(solid.GetVolume(root.Region), FLT_EPSILON);
            const int32_t precision = glm::max(InSettings.HullPrecision, 1);

            pieces.Add(std::move(root));
            while (pieces.Size() < InSettings.HullCount) {
                int32_t worst = 0;
                for (int32_t i = 1; i < pieces.Size(); i++) {
                    if (pieces[i].Concavity > pieces[worst].Concavity) {
                        worst = i;
                    }
                }

                SplitPlane plane;
                if (pieces[worst].Concavity <= minConcavity || !FindBestSplit(pieces[worst], solid, precision, plane)) {
                    break;
                }

                Piece below;
                Piece above;
                Split(pieces[worst], plane, below, above);
                if (below.Triangles.IsEmpty() || above.Triangles.IsEmpty()) {
                    pieces[worst].Concavity = 0.0f;
                    continue;
                }
                MeasureConcavity(below, solid);
                MeasureConcavity(above, solid);
                pieces.RemoveAt(worst);
                pieces.Add(std::move(below));
                pieces.Add(std::move(above));
            }
        } else {
            pieces.Add(std::move(root));
        }

        Array<ConvexCollider> hulls;
        for (const Piece& piece : pieces) {
            ConvexCollider hull;
            if (ConvexHullBuilder::Build(UniquePoints(piece.Triangles), InSettings.MaxHullVertices, hull)) {
                hulls.Add(std::move(hull));
            }
        }
        return hulls;
    }

}
