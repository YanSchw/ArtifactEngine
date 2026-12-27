#pragma once
#include "ShapeNode.h"
#include "Assets/Mesh.h"
#include "ConcaveShapeNode.gen.h"

class ConcaveShapeNode : public ShapeNode {
public:
    ARTIFACT_CLASS();

    virtual PhysicsShapeDesc GetShapeDesc() const override {
        PhysicsShapeDesc shape;
        shape.Type = PhysicsShapeType::ConcaveMesh;
        shape.SourceMesh = m_Mesh.Get();
        return shape;
    }

    FUNCTION(Pure)
    Mesh* GetMesh() const { return m_Mesh.Get(); }
    FUNCTION()
    void SetMesh(Mesh* InMesh) {
        m_Mesh = InMesh;
        RefreshShape();
    }

private:
    PROPERTY()
    WeakObjectPtr<Mesh> m_Mesh;
};
