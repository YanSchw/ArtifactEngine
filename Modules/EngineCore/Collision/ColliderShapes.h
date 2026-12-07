#pragma once
#include "Common/Types.h"
#include "Common/Array.h"
#include "Object/Struct.h"
#include "ColliderShapes.gen.h"

// Plain collision shape descriptions

struct BoxCollider {
    ARTIFACT_STRUCT();

    Quat GetRotationQuat() const { return Quat(glm::radians(Rotation)); }

    PROPERTY()
    Vec3 Center = Vec3(0.0f);

    PROPERTY()
    Vec3 Rotation = Vec3(0.0f);

    PROPERTY()
    Vec3 HalfExtents = Vec3(0.5f);
};

struct SphereCollider {
    ARTIFACT_STRUCT();

    PROPERTY()
    Vec3 Center = Vec3(0.0f);

    PROPERTY()
    float Radius = 0.5f;
};

struct CapsuleCollider {
    ARTIFACT_STRUCT();

    Quat GetRotationQuat() const { return Quat(glm::radians(Rotation)); }

    PROPERTY()
    Vec3 Center = Vec3(0.0f);

    PROPERTY()
    Vec3 Rotation = Vec3(0.0f);

    PROPERTY()
    float Radius = 0.5f;

    PROPERTY()
    float HalfHeight = 0.5f;
};

struct PlaneCollider {
    ARTIFACT_STRUCT();

    Quat GetRotationQuat() const { return Quat(glm::radians(Rotation)); }

    PROPERTY()
    Vec3 Center = Vec3(0.0f);

    PROPERTY()
    Vec3 Rotation = Vec3(0.0f);

    PROPERTY()
    float HalfExtent = 0.5f;
};

struct ConvexCollider {
    ARTIFACT_STRUCT();

    PROPERTY()
    Array<Vec3> Vertices;

    PROPERTY()
    Array<uint32_t> Indices;
};
