#pragma once
#include "GameFramework/PhysicsTypes.h"
#include "Common/Map.h"
#include "Common/UUID.h"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>

using MeshShapeCache = Map<UUID, JPH::ShapeRefC>;

namespace JoltShapes {
    JPH::ShapeRefC Create(const PhysicsShapeDesc& InShape, MeshShapeCache& InOutMeshShapes);
    JPH::ShapeRefC CreateCompound(const Array<PhysicsShapeDesc>& InShapes, MeshShapeCache& InOutMeshShapes);
}
