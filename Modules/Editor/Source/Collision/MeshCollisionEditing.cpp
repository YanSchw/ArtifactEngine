#include "MeshCollisionEditing.h"
#include "ConvexDecomposition.h"
#include "Assets/Mesh.h"
#include "Assets/MeshProcessing.h"
#include "Core/Log.h"
#include "GameFramework/DebugDraw.h"
#include "GameFramework/Node3D.h"
#include "RHI/Vertex.h"
#include "RHI/VertexBuffer.h"
#include "Serialization/Assets/MeshImporter.h"
#include <unordered_map>
#include <unordered_set>

namespace MeshCollisionEditing {

    static int32_t LongestAxis(const Vec3& InExtents) {
        return InExtents.x >= InExtents.y && InExtents.x >= InExtents.z ? 0 : InExtents.y >= InExtents.z ? 1 : 2;
    }

    static CapsuleCollider FitCapsule(const Vec3& InCenter, const Vec3& InExtents) {
        static const Vec3 alignYWith[3] = { Vec3(0.0f, 0.0f, 90.0f), Vec3(0.0f), Vec3(90.0f, 0.0f, 0.0f) };
        const int32_t axis = LongestAxis(InExtents);

        CapsuleCollider capsule;
        capsule.Center = InCenter;
        capsule.Rotation = alignYWith[axis];
        capsule.Radius = glm::max(InExtents[(axis + 1) % 3], InExtents[(axis + 2) % 3]);
        capsule.HalfHeight = glm::max(InExtents[axis] - capsule.Radius, 0.0f);
        return capsule;
    }

    void AddFittedShape(Mesh& OutMesh, MeshColliderShape InShape) {
        const Vec3 center = OutMesh.GetBoundsCenter();
        const Vec3 extents = OutMesh.GetBoundsExtents();
        MeshCollision collision = OutMesh.GetCollision();

        switch (InShape) {
            case MeshColliderShape::Box: {
                BoxCollider box;
                box.Center = center;
                box.HalfExtents = extents;
                collision.Boxes.Add(box);
                break;
            }
            case MeshColliderShape::Sphere: {
                SphereCollider sphere;
                sphere.Center = center;
                sphere.Radius = OutMesh.GetBoundsRadius();
                collision.Spheres.Add(sphere);
                break;
            }
            case MeshColliderShape::Capsule:
                collision.Capsules.Add(FitCapsule(center, extents));
                break;
            case MeshColliderShape::Plane: {
                PlaneCollider plane;
                plane.Center = center + Vec3(0.0f, extents.y, 0.0f);
                plane.HalfExtent = glm::max(extents.x, extents.z);
                collision.Planes.Add(plane);
                break;
            }
        }
        OutMesh.SetCollision(collision);
    }

    bool GenerateConvexHulls(Mesh& OutMesh) {
        ImportedMesh imported;
        if (!OutMesh.ImportSource(imported)) {
            return false;
        }

        Array<Vec3> positions;
        for (const Vertex& vertex : imported.Vertices) {
            positions.Add(vertex.Position);
        }

        Array<ConvexCollider> hulls = ConvexDecomposition::Decompose(positions, imported.Indices, OutMesh.GetConvexDecompositionSettings());
        if (hulls.IsEmpty()) {
            AE_WARN("'{0}' encloses no volume to build convex collision from", OutMesh.GetDisplayName());
            return false;
        }

        MeshCollision collision = OutMesh.GetCollision();
        collision.ConvexHulls = std::move(hulls);
        OutMesh.SetCollision(collision);
        return true;
    }

    void RemoveConvexHulls(Mesh& OutMesh) {
        MeshCollision collision = OutMesh.GetCollision();
        collision.ConvexHulls.Clear();
        OutMesh.SetCollision(collision);
    }

    void RemoveAll(Mesh& OutMesh) {
        OutMesh.SetCollision(MeshCollision());
    }

    static void DrawPlane(World* InWorld, const Vec3& InCenter, const Quat& InRotation, float InHalfExtent, const Color& InColor, float InThickness) {
        const Vec3 right = InRotation * VecUtils::Right * InHalfExtent;
        const Vec3 forward = InRotation * VecUtils::Forward * InHalfExtent;
        const Vec3 corners[4] = { InCenter - right - forward, InCenter + right - forward, InCenter + right + forward, InCenter - right + forward };
        for (int32_t i = 0; i < 4; i++) {
            DebugDraw::Line(InWorld, corners[i], corners[(i + 1) % 4], InColor, InThickness);
        }
        DebugDraw::Line(InWorld, corners[0], corners[2], InColor, InThickness);
        DebugDraw::Line(InWorld, corners[1], corners[3], InColor, InThickness);
        DebugDraw::Line(InWorld, InCenter, InCenter + InRotation * VecUtils::Up * (InHalfExtent * 0.25f), InColor, InThickness);
    }

    static void DrawHull(World* InWorld, const ConvexCollider& InHull, const Mat4& InTransform, const Color& InColor, float InThickness) {
        std::unordered_set<uint64_t> drawn;
        for (int32_t i = 0; i + 2 < InHull.Indices.Size(); i += 3) {
            for (int32_t edge = 0; edge < 3; edge++) {
                const uint32_t a = InHull.Indices[i + edge];
                const uint32_t b = InHull.Indices[i + (edge + 1) % 3];
                if (a >= (uint32_t)InHull.Vertices.Size() || b >= (uint32_t)InHull.Vertices.Size()
                    || !drawn.insert(((uint64_t)glm::min(a, b) << 32) | glm::max(a, b)).second) {
                    continue;
                }
                DebugDraw::Line(InWorld, Vec3(InTransform * Vec4(InHull.Vertices[a], 1.0f)),
                                Vec3(InTransform * Vec4(InHull.Vertices[b], 1.0f)), InColor, InThickness);
            }
        }
    }

    void Draw(World* InWorld, const MeshCollision& InCollision, const Node3D& InNode, const Color& InColor, float InThickness) {
        const Mat4 transform = InNode.GetTransformMatrix();
        const Quat rotation = InNode.GetRotation();
        const Vec3 scale = glm::abs(InNode.GetScale());
        const float radialScale = glm::max(scale.x, scale.z);
        auto toWorld = [&transform](const Vec3& InPoint) { return Vec3(transform * Vec4(InPoint, 1.0f)); };

        for (const BoxCollider& box : InCollision.Boxes) {
            DebugDraw::Box(InWorld, toWorld(box.Center), box.HalfExtents * scale, rotation * box.GetRotationQuat(), InColor, InThickness);
        }
        for (const SphereCollider& sphere : InCollision.Spheres) {
            DebugDraw::Sphere(InWorld, toWorld(sphere.Center), sphere.Radius * glm::max(radialScale, scale.y), InColor, InThickness);
        }
        for (const CapsuleCollider& capsule : InCollision.Capsules) {
            DebugDraw::Capsule(InWorld, toWorld(capsule.Center), capsule.HalfHeight * scale.y, capsule.Radius * radialScale,
                               rotation * capsule.GetRotationQuat(), InColor, InThickness);
        }
        for (const PlaneCollider& plane : InCollision.Planes) {
            DrawPlane(InWorld, toWorld(plane.Center), rotation * plane.GetRotationQuat(), plane.HalfExtent * radialScale, InColor, InThickness);
        }
        for (const ConvexCollider& hull : InCollision.ConvexHulls) {
            DrawHull(InWorld, hull, transform, InColor, InThickness);
        }
    }

    struct MeshWireframe {
        WeakObjectPtr<VertexBuffer> Source;
        Array<Vec3> LinePoints;
    };

    static Array<Vec3> CollectUniqueEdges(const ImportedMesh& InGeometry) {
        std::unordered_map<MeshProcessing::WeldKey, uint32_t, MeshProcessing::WeldKeyHasher> welded;
        auto weld = [&](uint32_t InVertex) {
            return welded.try_emplace(MeshProcessing::MakeWeldKey(InGeometry.Vertices[InVertex].Position), InVertex).first->second;
        };

        std::unordered_set<uint64_t> edges;
        Array<Vec3> linePoints;
        for (int32_t i = 0; i + 2 < InGeometry.Indices.Size(); i += 3) {
            const uint32_t corners[3] = { weld(InGeometry.Indices[i]), weld(InGeometry.Indices[i + 1]), weld(InGeometry.Indices[i + 2]) };
            for (int32_t edge = 0; edge < 3; edge++) {
                const uint32_t a = corners[edge];
                const uint32_t b = corners[(edge + 1) % 3];
                if (edges.insert(((uint64_t)glm::min(a, b) << 32) | glm::max(a, b)).second) {
                    linePoints.Add(InGeometry.Vertices[a].Position);
                    linePoints.Add(InGeometry.Vertices[b].Position);
                }
            }
        }
        return linePoints;
    }

    static const Array<Vec3>& GetWireframe(const Mesh& InMesh) {
        static Map<UUID, MeshWireframe> s_Wireframes;

        MeshWireframe& wireframe = s_Wireframes[InMesh.GetId()];
        if (wireframe.Source.Get() != InMesh.GetVertexBuffer()) {
            wireframe.Source = InMesh.GetVertexBuffer();
            wireframe.LinePoints.Clear();

            ImportedMesh geometry;
            if (InMesh.ReadGeometry(geometry)) {
                wireframe.LinePoints = CollectUniqueEdges(geometry);
            }
        }
        return wireframe.LinePoints;
    }

    void DrawConcave(World* InWorld, const Mesh& InMesh, const Node3D& InNode, const Color& InColor, float InThickness) {
        static constexpr uint32_t maxWireframeIndices = 60000;
        const VertexBuffer* vertexBuffer = InMesh.GetVertexBuffer();
        if (!vertexBuffer) {
            return;
        }

        const Mat4 transform = InNode.GetTransformMatrix();
        if (vertexBuffer->GetIndexCount() > maxWireframeIndices) {
            DebugDraw::Box(InWorld, Vec3(transform * Vec4(InMesh.GetBoundsCenter(), 1.0f)), InMesh.GetBoundsExtents() * glm::abs(InNode.GetScale()),
                           InNode.GetRotation(), InColor, InThickness);
            return;
        }
        const Array<Vec3>& linePoints = GetWireframe(InMesh);
        for (int32_t i = 0; i < linePoints.Size(); i += 2) {
            DebugDraw::Line(InWorld, Vec3(transform * Vec4(linePoints[i], 1.0f)), Vec3(transform * Vec4(linePoints[i + 1], 1.0f)), InColor, InThickness);
        }
    }

    void Draw(World* InWorld, const Mesh& InMesh, const Node3D& InNode, const Color& InColor, float InThickness) {
        Draw(InWorld, InMesh.GetCollision(), InNode, InColor, InThickness);
        if (InMesh.GetCollision().UseConcaveMesh) {
            DrawConcave(InWorld, InMesh, InNode, InColor, InThickness);
        }
    }

}
