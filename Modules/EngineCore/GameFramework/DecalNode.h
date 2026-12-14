#pragma once
#include "Node3D.h"
#include "Object/Pointer.h"
#include "DecalNode.gen.h"

class Material;
class ShaderData;

/** Projects a Deferred Decal material along its forward vector onto the GBuffer inside a box around this node. */
class DecalNode : public Node3D {
public:
    ARTIFACT_CLASS();

    DecalNode();
    ~DecalNode();

    FUNCTION(Pure)
    Material* GetMaterial() const;
    FUNCTION()
    void SetMaterial(Material* InMaterial) { m_Material = InMaterial; }

    FUNCTION(Pure)
    Vec3 GetExtents() const { return m_Extents; }
    FUNCTION()
    void SetExtents(const Vec3& InExtents) { m_Extents = InExtents; }

    FUNCTION(Pure)
    int32_t GetSortOrder() const { return m_SortOrder; }
    FUNCTION()
    void SetSortOrder(int32_t InSortOrder) { m_SortOrder = InSortOrder; }

    /** Maps the unit cube onto the projection box. */
    Mat4 GetProjectionMatrix() const;
    ShaderData* GetShaderData();

private:
    PROPERTY()
    WeakObjectPtr<Material> m_Material;

    /** Half the size of the projection box in local space; the decal projects along Z. */
    PROPERTY()
    Vec3 m_Extents = Vec3(1.0f, 1.0f, 0.5f);

    /** Higher orders are applied on top of lower ones. */
    PROPERTY()
    int32_t m_SortOrder = 0;

    SharedObjectPtr<ShaderData> m_ShaderData;
};
