#pragma once
#include "Collision/MeshCollision.h"

class Mesh;
class Node3D;
class World;

enum class MeshColliderShape : uint8_t {
    Box,
    Sphere,
    Capsule,
    Plane
};

namespace MeshCollisionEditing {
    void AddFittedShape(Mesh& OutMesh, MeshColliderShape InShape);
    bool GenerateConvexHulls(Mesh& OutMesh);
    void RemoveConvexHulls(Mesh& OutMesh);
    void RemoveAll(Mesh& OutMesh);

    void Draw(World* InWorld, const Mesh& InMesh, const Node3D& InNode, const Color& InColor, float InThickness);
    void DrawConcave(World* InWorld, const Mesh& InMesh, const Node3D& InNode, const Color& InColor, float InThickness);
    void Draw(World* InWorld, const MeshCollision& InCollision, const Node3D& InNode, const Color& InColor, float InThickness);
}
