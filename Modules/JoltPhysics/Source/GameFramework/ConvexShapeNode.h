#pragma once
#include "ShapeNode.h"
#include "ConvexShapeNode.gen.h"

class ConvexShapeNode : public ShapeNode {
public:
    ARTIFACT_CLASS();

    virtual PhysicsShapeDesc GetShapeDesc() const override {
        PhysicsShapeDesc shape;
        shape.Type = PhysicsShapeType::ConvexHull;
        shape.Points = m_Vertices;
        return shape;
    }

    const Array<Vec3>& GetVertices() const { return m_Vertices; }
    const Array<uint32_t>& GetIndices() const { return m_Indices; }
    void SetHull(const Array<Vec3>& InVertices, const Array<uint32_t>& InIndices) {
        m_Vertices = InVertices;
        m_Indices = InIndices;
        RefreshShape();
    }

private:
    PROPERTY()
    Array<Vec3> m_Vertices;

    PROPERTY()
    Array<uint32_t> m_Indices;
};
