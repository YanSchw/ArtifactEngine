#pragma once
#include "ShapeNode.h"
#include "PlaneShapeNode.gen.h"

class PlaneShapeNode : public ShapeNode {
public:
    ARTIFACT_CLASS();

    virtual PhysicsShapeDesc GetShapeDesc() const override {
        PhysicsShapeDesc shape;
        shape.Type = PhysicsShapeType::Plane;
        shape.HalfExtents = Vec3(m_HalfExtent, 0.0f, m_HalfExtent);
        return shape;
    }

    FUNCTION(Pure)
    float GetHalfExtent() const { return m_HalfExtent; }
    FUNCTION()
    void SetHalfExtent(float InHalfExtent) {
        m_HalfExtent = InHalfExtent;
        RefreshShape();
    }

private:
    PROPERTY()
    float m_HalfExtent = 50.0f;
};
