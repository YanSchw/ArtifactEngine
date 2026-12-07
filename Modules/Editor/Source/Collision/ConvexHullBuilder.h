#pragma once
#include "Collision/ColliderShapes.h"

namespace ConvexHullBuilder {
    bool Build(const Array<Vec3>& InPoints, int32_t InMaxVertices, ConvexCollider& OutHull);
    float ComputeVolume(const ConvexCollider& InHull);
}
