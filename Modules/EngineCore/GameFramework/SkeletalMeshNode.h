#pragma once
#include "Node3D.h"
#include "NodeReference.h"
#include "StaticMeshNode.h"
#include "Object/Pointer.h"
#include "Rendering/Skinning.h"
#include "SkeletalMeshNode.gen.h"

class Material;
class ShaderData;
class SkeletalMesh;
class SkeletonBoneNode;
class SkeletonNode;
class UniformBuffer;

class SkeletalMeshNode : public Node3D {
public:
    ARTIFACT_CLASS();

    SkeletalMeshNode();
    ~SkeletalMeshNode();

    ShaderData* GetPerMeshShaderData();
    UniformBuffer* UpdateBoneMatrices();
    const Array<Mat4>& GetSkinMatrices();

    FUNCTION(Pure)
    SkeletalMesh* GetMesh() const;
    FUNCTION()
    void SetMesh(SkeletalMesh* InMesh);

    FUNCTION(Pure)
    SkeletonNode* GetSkeletonNode();
    FUNCTION()
    void SetSkeletonNode(SkeletonNode* InSkeleton);

    FUNCTION(Pure)
    Material* GetMaterial(int32_t InSlot = 0) const;
    FUNCTION(Pure)
    Material* GetMaterialOverride(int32_t InSlot) const;
    FUNCTION()
    void SetMaterialOverride(int32_t InSlot, Material* InMaterial);

    FUNCTION(Pure)
    bool DoesCastShadow() const { return m_CastShadow; }
    FUNCTION()
    void SetCastShadow(bool InCastShadow) { m_CastShadow = InCastShadow; }

private:
    void ResolveBones(SkeletonNode* InSkeleton, SkeletalMesh& InMesh);

    SharedObjectPtr<ShaderData> m_PerMeshShaderData;
    BoneMatrixBuffer m_BoneBuffer;
    uint64_t m_UploadedFrame = ~0ull;
    Array<Mat4> m_SkinMatrices;
    Array<WeakObjectPtr<SkeletonBoneNode>> m_BoneNodes;
    WeakObjectPtr<SkeletonNode> m_ResolvedSkeleton;
    WeakObjectPtr<SkeletalMesh> m_ResolvedMesh;
    uint32_t m_ResolvedBonesRevision = 0;
    uint32_t m_ResolvedMeshRevision = 0;

    PROPERTY()
    WeakObjectPtr<SkeletalMesh> m_Mesh;

    PROPERTY()
    NodeReference m_Skeleton = NodeReference(NodeReference::Parent);

    PROPERTY()
    Array<WeakObjectPtr<Material>> m_MaterialOverrides;

    PROPERTY()
    bool m_CastShadow = true;
};
