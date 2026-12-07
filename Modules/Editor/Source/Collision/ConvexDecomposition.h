#pragma once
#include "Collision/MeshCollision.h"

namespace ConvexDecomposition {
    Array<ConvexCollider> Decompose(const Array<Vec3>& InPositions, const Array<uint32_t>& InIndices, const ConvexDecompositionSettings& InSettings);
}
