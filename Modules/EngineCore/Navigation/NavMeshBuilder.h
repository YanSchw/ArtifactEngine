#pragma once
#include "NavMesh.h"

class NavMeshBuilder {
public:
    static std::shared_ptr<NavMesh> Build(const Array<Vec3>& InTriangles, const Vec3& InHalfExtents,
                                          const NavMeshAgentParams& InAgent, const NavMeshBuildSettings& InSettings);
};
