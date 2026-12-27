#include "StaticMeshColliders.h"
#include "BoxShapeNode.h"
#include "CapsuleShapeNode.h"
#include "ConcaveShapeNode.h"
#include "ConvexShapeNode.h"
#include "PlaneShapeNode.h"
#include "RigidBodyNode.h"
#include "SphereShapeNode.h"
#include "Assets/Mesh.h"
#include "GameFramework/StaticMeshNode.h"

namespace StaticMeshColliders {

    template<typename T>
    static T& SpawnShape(StaticMeshNode& InParent, const String& InName, int32_t InIndex, const Vec3& InCenter, const Quat& InRotation) {
        T* shape = Cast<T>(InParent.CreateChild(T::StaticClass()));
        shape->SetName(InIndex == 0 ? InName : InName + std::to_string(InIndex));
        shape->SetLocalPosition(InCenter);
        shape->SetLocalRotation(InRotation);
        return *shape;
    }

    static void RefreshOwningRigidBody(StaticMeshNode& InNode) {
        for (Node* parent = InNode.GetParent(); parent != nullptr; parent = parent->GetParent()) {
            if (RigidBodyNode* body = Cast<RigidBodyNode>(parent)) {
                body->RefreshBody();
                return;
            }
        }
    }

    void Spawn(StaticMeshNode& InNode) {
        Mesh* mesh = InNode.GetMesh();
        if (!mesh || mesh->GetCollision().IsEmpty()) {
            return;
        }
        const MeshCollision& collision = mesh->GetCollision();

        for (int32_t i = 0; i < collision.Boxes.Size(); i++) {
            const BoxCollider& box = collision.Boxes[i];
            SpawnShape<BoxShapeNode>(InNode, "BoxCollider", i, box.Center, box.GetRotationQuat()).SetHalfExtents(box.HalfExtents);
        }
        for (int32_t i = 0; i < collision.Spheres.Size(); i++) {
            const SphereCollider& sphere = collision.Spheres[i];
            SpawnShape<SphereShapeNode>(InNode, "SphereCollider", i, sphere.Center, Quat(1.0f, 0.0f, 0.0f, 0.0f)).SetRadius(sphere.Radius);
        }
        for (int32_t i = 0; i < collision.Capsules.Size(); i++) {
            const CapsuleCollider& capsule = collision.Capsules[i];
            CapsuleShapeNode& shape = SpawnShape<CapsuleShapeNode>(InNode, "CapsuleCollider", i, capsule.Center, capsule.GetRotationQuat());
            shape.SetRadius(capsule.Radius);
            shape.SetHalfHeight(capsule.HalfHeight);
        }
        for (int32_t i = 0; i < collision.Planes.Size(); i++) {
            const PlaneCollider& plane = collision.Planes[i];
            SpawnShape<PlaneShapeNode>(InNode, "PlaneCollider", i, plane.Center, plane.GetRotationQuat()).SetHalfExtent(plane.HalfExtent);
        }
        for (int32_t i = 0; i < collision.ConvexHulls.Size(); i++) {
            const ConvexCollider& hull = collision.ConvexHulls[i];
            SpawnShape<ConvexShapeNode>(InNode, "ConvexCollider", i, Vec3(0.0f), Quat(1.0f, 0.0f, 0.0f, 0.0f)).SetHull(hull.Vertices, hull.Indices);
        }
        if (collision.UseConcaveMesh) {
            SpawnShape<ConcaveShapeNode>(InNode, "ConcaveCollider", 0, Vec3(0.0f), Quat(1.0f, 0.0f, 0.0f, 0.0f)).SetMesh(mesh);
        }

        RefreshOwningRigidBody(InNode);
    }

}
