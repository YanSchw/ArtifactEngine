#pragma once
#include "Common/Array.h"
#include "Common/Types.h"

#include <cmath>
#include <unordered_map>

namespace MeshProcessing {

struct WeldKey {
    int64_t X = 0;
    int64_t Y = 0;
    int64_t Z = 0;

    bool operator==(const WeldKey& InOther) const {
        return X == InOther.X && Y == InOther.Y && Z == InOther.Z;
    }
};

struct WeldKeyHasher {
    size_t operator()(const WeldKey& InKey) const {
        return std::hash<int64_t>()(InKey.X) ^ (std::hash<int64_t>()(InKey.Y) << 1)
             ^ (std::hash<int64_t>()(InKey.Z) << 2);
    }
};

inline WeldKey MakeWeldKey(const Vec3& InPosition) {
    constexpr float grid = 10000.0f;
    return { (int64_t)std::llround(InPosition.x * grid),
             (int64_t)std::llround(InPosition.y * grid),
             (int64_t)std::llround(InPosition.z * grid) };
}

template<typename TVertex>
Vec3 GetFaceNormal(const Array<TVertex>& InVertices, const Array<uint32_t>& InIndices, int32_t InTriangle) {
    const Vec3& a = InVertices[InIndices[InTriangle]].Position;
    const Vec3& b = InVertices[InIndices[InTriangle + 1]].Position;
    const Vec3& c = InVertices[InIndices[InTriangle + 2]].Position;
    return glm::cross(b - a, c - a);
}

template<typename TVertex>
bool HasNormals(const Array<TVertex>& InVertices) {
    for (const TVertex& vertex : InVertices) {
        if (glm::dot(vertex.Normal, vertex.Normal) > 0.0f) {
            return true;
        }
    }
    return false;
}

/** Face normals, area weighted by the cross product's own length, averaged over every face meeting
 *  at a position. A face that disagrees with that average by more than the crease angle is an edge
 *  the model means to keep, so it stays on its own normal and a cube stays a cube. */
template<typename TVertex>
void GenerateSmoothNormals(Array<TVertex>& OutVertices, const Array<uint32_t>& InIndices) {
    const float creaseThreshold = glm::cos(glm::radians(60.0f));
    std::unordered_map<WeldKey, Vec3, WeldKeyHasher> welded;

    for (int32_t i = 0; i + 2 < InIndices.Size(); i += 3) {
        const Vec3 faceNormal = GetFaceNormal(OutVertices, InIndices, i);
        for (int32_t corner = 0; corner < 3; corner++) {
            const WeldKey key = MakeWeldKey(OutVertices[InIndices[i + corner]].Position);
            welded.try_emplace(key, Vec3(0.0f)).first->second += faceNormal;
        }
    }

    for (int32_t i = 0; i + 2 < InIndices.Size(); i += 3) {
        const Vec3 faceNormal = GetFaceNormal(OutVertices, InIndices, i);
        const Vec3 faceDirection = glm::dot(faceNormal, faceNormal) > 0.0f
            ? glm::normalize(faceNormal)
            : VecUtils::Up;

        for (int32_t corner = 0; corner < 3; corner++) {
            TVertex& vertex = OutVertices[InIndices[i + corner]];
            const Vec3 accumulated = welded.at(MakeWeldKey(vertex.Position));
            const Vec3 smoothed = glm::dot(accumulated, accumulated) > 0.0f
                ? glm::normalize(accumulated)
                : faceDirection;

            vertex.Normal = glm::dot(smoothed, faceDirection) >= creaseThreshold ? smoothed : faceDirection;
        }
    }
}

template<typename TVertex>
void ApplyImportTransform(Array<TVertex>& OutVertices, const Vec3& InScale, const Vec3& InOffset) {
    // A non-uniform import scale skews the surface, so normals follow the inverse scale.
    const Vec3 normalScale = 1.0f / glm::max(glm::abs(InScale), Vec3(1e-4f));
    for (TVertex& vertex : OutVertices) {
        vertex.Position = vertex.Position * InScale + InOffset;
        const Vec3 normal = vertex.Normal * normalScale;
        vertex.Normal = glm::dot(normal, normal) > 0.0f ? glm::normalize(normal) : VecUtils::Up;
    }
}

template<typename TVertex>
void ComputeBounds(const Array<TVertex>& InVertices, Vec3& OutCenter, Vec3& OutExtents, float& OutRadius) {
    Vec3 boundsMin = Vec3(0.0f);
    Vec3 boundsMax = Vec3(0.0f);
    for (int32_t i = 0; i < InVertices.Size(); i++) {
        boundsMin = i == 0 ? InVertices[i].Position : glm::min(boundsMin, InVertices[i].Position);
        boundsMax = i == 0 ? InVertices[i].Position : glm::max(boundsMax, InVertices[i].Position);
    }
    OutCenter = (boundsMin + boundsMax) * 0.5f;
    OutExtents = (boundsMax - boundsMin) * 0.5f;
    OutRadius = glm::max(glm::length(boundsMax - OutCenter), 0.001f);
}

}
