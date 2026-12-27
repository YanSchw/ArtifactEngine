#include "JoltShapes.h"
#include "JoltConversion.h"
#include "Assets/Mesh.h"
#include "Core/Log.h"
#include "RHI/Vertex.h"
#include "Serialization/Assets/MeshImporter.h"
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/PlaneShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>

namespace JoltShapes {

    static constexpr float MinExtent = 0.001f;

    static float MinComponent(const Vec3& InVector) {
        return glm::min(InVector.x, glm::min(InVector.y, InVector.z));
    }

    static float MaxComponent(const Vec3& InVector) {
        return glm::max(InVector.x, glm::max(InVector.y, InVector.z));
    }

    static JPH::ShapeRefC Build(const JPH::ShapeSettings& InSettings) {
        const JPH::ShapeSettings::ShapeResult result = InSettings.Create();
        if (result.HasError()) {
            AE_ERROR("Physics shape could not be created: {0}", result.GetError().c_str());
            return nullptr;
        }
        return result.Get();
    }

    static JPH::ShapeRefC BuildMesh(const Mesh& InMesh) {
        ImportedMesh geometry;
        if (!InMesh.ReadGeometry(geometry)) {
            return nullptr;
        }

        auto corner = [&geometry](int32_t InIndex) {
            const Vec3& position = geometry.Vertices[geometry.Indices[InIndex]].Position;
            return JPH::Float3(position.x, position.y, position.z);
        };
        JPH::TriangleList triangles;
        triangles.reserve(geometry.Indices.Size() / 3);
        for (int32_t i = 0; i + 2 < geometry.Indices.Size(); i += 3) {
            triangles.push_back(JPH::Triangle(corner(i), corner(i + 1), corner(i + 2)));
        }
        return Build(JPH::MeshShapeSettings(triangles));
    }

    static JPH::ShapeRefC FindOrBuildMesh(const Mesh& InMesh, MeshShapeCache& InOutMeshShapes) {
        if (!InMesh.GetId().IsValid()) {
            return BuildMesh(InMesh);
        }
        if (const JPH::ShapeRefC* cached = InOutMeshShapes.Find(InMesh.GetId())) {
            return *cached;
        }
        JPH::ShapeRefC shape = BuildMesh(InMesh);
        InOutMeshShapes[InMesh.GetId()] = shape;
        return shape;
    }

    static JPH::ShapeRefC CreatePrimitive(const PhysicsShapeDesc& InShape, MeshShapeCache& InOutMeshShapes) {
        const Vec3 scale = glm::abs(InShape.Scale);
        const float radialScale = glm::max(scale.x, scale.z);
        const float halfHeight = glm::max(InShape.HalfHeight * scale.y, MinExtent);
        const float radius = glm::max(InShape.Radius * radialScale, MinExtent);

        switch (InShape.Type) {
            case PhysicsShapeType::Box: {
                const Vec3 halfExtents = glm::max(InShape.HalfExtents * scale, Vec3(MinExtent));
                const float convexRadius = glm::min(JPH::cDefaultConvexRadius, MinComponent(halfExtents) * 0.5f);
                return Build(JPH::BoxShapeSettings(ToJolt(halfExtents), convexRadius));
            }
            case PhysicsShapeType::Sphere:
                return Build(JPH::SphereShapeSettings(glm::max(InShape.Radius * MaxComponent(scale), MinExtent)));
            case PhysicsShapeType::Capsule:
                return Build(JPH::CapsuleShapeSettings(halfHeight, radius));
            case PhysicsShapeType::Cylinder:
                return Build(JPH::CylinderShapeSettings(halfHeight, radius));
            case PhysicsShapeType::Plane: {
                const float halfExtent = glm::max(glm::max(InShape.HalfExtents.x * scale.x, InShape.HalfExtents.z * scale.z), MinExtent);
                return Build(JPH::PlaneShapeSettings(JPH::Plane(JPH::Vec3::sAxisY(), 0.0f), nullptr, halfExtent));
            }
            case PhysicsShapeType::ConvexHull: {
                JPH::Array<JPH::Vec3> points;
                points.reserve(InShape.Points.Size());
                for (const Vec3& point : InShape.Points) {
                    points.push_back(ToJolt(point * InShape.Scale));
                }
                return Build(JPH::ConvexHullShapeSettings(points));
            }
            case PhysicsShapeType::ConcaveMesh: {
                if (InShape.SourceMesh == nullptr) {
                    return nullptr;
                }
                JPH::ShapeRefC mesh = FindOrBuildMesh(*InShape.SourceMesh, InOutMeshShapes);
                if (mesh == nullptr || InShape.Scale == Vec3(1.0f)) {
                    return mesh;
                }
                return Build(JPH::ScaledShapeSettings(mesh, ToJolt(InShape.Scale)));
            }
        }
        return nullptr;
    }

    static bool HasLocalTransform(const PhysicsShapeDesc& InShape) {
        return InShape.LocalPosition != Vec3(0.0f) || InShape.LocalRotation != Quat(1.0f, 0.0f, 0.0f, 0.0f);
    }

    JPH::ShapeRefC Create(const PhysicsShapeDesc& InShape, MeshShapeCache& InOutMeshShapes) {
        JPH::ShapeRefC shape = CreatePrimitive(InShape, InOutMeshShapes);
        if (shape == nullptr || !HasLocalTransform(InShape)) {
            return shape;
        }
        return Build(JPH::RotatedTranslatedShapeSettings(ToJolt(InShape.LocalPosition), ToJolt(InShape.LocalRotation), shape));
    }

    JPH::ShapeRefC CreateCompound(const Array<PhysicsShapeDesc>& InShapes, MeshShapeCache& InOutMeshShapes) {
        Array<PhysicsShapeDesc> valid;
        Array<JPH::ShapeRefC> primitives;
        for (const PhysicsShapeDesc& shape : InShapes) {
            JPH::ShapeRefC primitive = CreatePrimitive(shape, InOutMeshShapes);
            if (primitive != nullptr) {
                valid.Add(shape);
                primitives.Add(primitive);
            }
        }

        if (primitives.IsEmpty()) {
            return nullptr;
        }
        if (primitives.Size() == 1) {
            return HasLocalTransform(valid[0])
                ? Build(JPH::RotatedTranslatedShapeSettings(ToJolt(valid[0].LocalPosition), ToJolt(valid[0].LocalRotation), primitives[0]))
                : primitives[0];
        }

        JPH::StaticCompoundShapeSettings compound;
        for (int32_t i = 0; i < primitives.Size(); i++) {
            compound.AddShape(ToJolt(valid[i].LocalPosition), ToJolt(valid[i].LocalRotation), primitives[i]);
        }
        return Build(compound);
    }

}
