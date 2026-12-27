#pragma once
#include "ColliderShapes.h"
#include "MeshCollision.gen.h"

// Collision data stored on a Mesh asset

struct MeshCollision {
    ARTIFACT_STRUCT();

    bool IsEmpty() const {
        return Boxes.IsEmpty() && Spheres.IsEmpty() && Capsules.IsEmpty() && Planes.IsEmpty() && ConvexHulls.IsEmpty() && !UseConcaveMesh;
    }

    PROPERTY()
    Array<BoxCollider> Boxes;

    PROPERTY()
    Array<SphereCollider> Spheres;

    PROPERTY()
    Array<CapsuleCollider> Capsules;

    PROPERTY()
    Array<PlaneCollider> Planes;

    PROPERTY()
    Array<ConvexCollider> ConvexHulls;

    PROPERTY()
    bool UseConcaveMesh = false;
};

struct ConvexDecompositionSettings {
    ARTIFACT_STRUCT();

    PROPERTY(Range = (1, 64))
    int32_t HullCount = 4;

    PROPERTY(Range = (4, 256))
    int32_t MaxHullVertices = 32;

    PROPERTY(Range = (4, 64))
    int32_t HullPrecision = 16;
};
