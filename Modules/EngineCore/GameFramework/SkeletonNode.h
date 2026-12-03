#pragma once
#include "Node3D.h"
#include "Object/Pointer.h"
#include "SkeletonNode.gen.h"

class Skeleton;
class SkeletonBoneNode;

class SkeletonNode : public Node3D {
public:
    ARTIFACT_CLASS();

    FUNCTION(Pure)
    Skeleton* GetSkeleton() const;
    FUNCTION()
    void SetSkeleton(Skeleton* InSkeleton);

    FUNCTION(Pure)
    int32_t GetBoneCount() const { return m_Bones.Size(); }
    FUNCTION(Pure)
    SkeletonBoneNode* GetBone(int32_t InBone) const;
    FUNCTION(Pure)
    SkeletonBoneNode* FindBone(const String& InBoneName) const;
    FUNCTION()
    void ResetToRestPose();

    void RebuildBones();
    uint32_t GetBonesRevision() const { return m_BonesRevision; }
    bool IsOutOfDate() const;

private:
    void CollectBoneNodes(Node& InNode, Array<WeakObjectPtr<SkeletonBoneNode>>& OutBones) const;

    PROPERTY(OnChanged = RebuildBones)
    WeakObjectPtr<Skeleton> m_Skeleton;

    Array<WeakObjectPtr<SkeletonBoneNode>> m_Bones;
    uint32_t m_BonesRevision = 0;
    uint32_t m_BuiltSkeletonRevision = 0;
};
