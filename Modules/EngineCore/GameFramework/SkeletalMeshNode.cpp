#include "SkeletalMeshNode.h"
#include "SkeletonBoneNode.h"
#include "SkeletonNode.h"
#include "Assets/Material.h"
#include "Assets/SkeletalMesh.h"
#include "Rendering/RenderingAPI.h"
#include "Rendering/ShaderData.h"

SkeletalMeshNode::SkeletalMeshNode() {
    m_PerMeshShaderData = new ShaderData();
}

SkeletalMeshNode::~SkeletalMeshNode() {
    m_PerMeshShaderData = nullptr;
}

ShaderData* SkeletalMeshNode::GetPerMeshShaderData() {
    MeshShaderData data;
    data.WorldTransform = GetTransformMatrix();
    data.NodeId = GetNodeId();
    m_PerMeshShaderData->Set(data);
    return m_PerMeshShaderData;
}

void SkeletalMeshNode::ResolveBones(SkeletonNode* InSkeleton, SkeletalMesh& InMesh) {
    const uint32_t bonesRevision = InSkeleton ? InSkeleton->GetBonesRevision() : 0;
    if (m_ResolvedSkeleton.Get() == InSkeleton && m_ResolvedMesh.Get() == &InMesh
        && m_ResolvedBonesRevision == bonesRevision && m_ResolvedMeshRevision == InMesh.GetRevision()) {
        return;
    }
    m_ResolvedSkeleton = InSkeleton;
    m_ResolvedMesh = &InMesh;
    m_ResolvedBonesRevision = bonesRevision;
    m_ResolvedMeshRevision = InMesh.GetRevision();

    m_BoneNodes.Clear();
    for (const SkeletalMeshBone& bone : InMesh.GetBones()) {
        SkeletonBoneNode* node = InSkeleton ? InSkeleton->FindBone(bone.Name) : nullptr;
        if (InSkeleton && !node) {
            AE_WARN("'{0}' has no bone '{1}' for '{2}'; it stays in its bind pose", InSkeleton->GetName(), bone.Name, GetName());
        }
        m_BoneNodes.Add(node);
    }
}

const Array<Mat4>& SkeletalMeshNode::GetSkinMatrices() {
    SkeletalMesh* mesh = m_Mesh.Get();
    if (!mesh) {
        m_SkinMatrices.Clear();
        return m_SkinMatrices;
    }

    ResolveBones(GetSkeletonNode(), *mesh);
    const Array<SkeletalMeshBone>& bones = mesh->GetBones();
    const Mat4 worldToMesh = glm::inverse(GetTransformMatrix());
    m_SkinMatrices.Resize(bones.Size());
    for (int32_t i = 0; i < bones.Size(); i++) {
        SkeletonBoneNode* node = i < m_BoneNodes.Size() ? m_BoneNodes[i].Get() : nullptr;
        m_SkinMatrices[i] = node ? worldToMesh * node->GetTransformMatrix() * bones[i].InverseBindMatrix : Mat4(1.0f);
    }
    return m_SkinMatrices;
}

UniformBuffer* SkeletalMeshNode::UpdateBoneMatrices() {
    RenderingAPI* api = RenderingAPI::GetInstance();
    const uint64_t frame = api ? api->GetSubmittedFrames() : 0;
    if (frame != m_UploadedFrame || !m_BoneBuffer.GetBuffer()) {
        m_BoneBuffer.Upload(GetSkinMatrices());
        m_UploadedFrame = frame;
    }
    return m_BoneBuffer.GetBuffer();
}

SkeletalMesh* SkeletalMeshNode::GetMesh() const {
    return m_Mesh;
}

void SkeletalMeshNode::SetMesh(SkeletalMesh* InMesh) {
    m_Mesh = InMesh;
}

SkeletonNode* SkeletalMeshNode::GetSkeletonNode() {
    return Cast<SkeletonNode>(m_Skeleton.Resolve(*this));
}

void SkeletalMeshNode::SetSkeletonNode(SkeletonNode* InSkeleton) {
    m_Skeleton = InSkeleton ? NodeReference::Between(*this, *InSkeleton) : NodeReference();
}

Material* SkeletalMeshNode::GetMaterial(int32_t InSlot) const {
    if (Material* material = GetMaterialOverride(InSlot)) {
        return material;
    }
    return m_Mesh ? m_Mesh->GetMaterial(InSlot) : nullptr;
}

Material* SkeletalMeshNode::GetMaterialOverride(int32_t InSlot) const {
    return InSlot >= 0 && InSlot < m_MaterialOverrides.Size() ? m_MaterialOverrides[InSlot].Get() : nullptr;
}

void SkeletalMeshNode::SetMaterialOverride(int32_t InSlot, Material* InMaterial) {
    if (InSlot < 0) {
        return;
    }
    while (m_MaterialOverrides.Size() <= InSlot) {
        m_MaterialOverrides.Add(WeakObjectPtr<Material>());
    }
    m_MaterialOverrides[InSlot] = InMaterial;
}
