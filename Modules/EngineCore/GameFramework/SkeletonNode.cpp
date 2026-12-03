#include "SkeletonNode.h"
#include "SkeletonBoneNode.h"
#include "Assets/Skeleton.h"
#include "Common/Map.h"

Skeleton* SkeletonNode::GetSkeleton() const {
    return m_Skeleton.Get();
}

void SkeletonNode::SetSkeleton(Skeleton* InSkeleton) {
    m_Skeleton = InSkeleton;
    RebuildBones();
}

SkeletonBoneNode* SkeletonNode::GetBone(int32_t InBone) const {
    return InBone >= 0 && InBone < m_Bones.Size() ? m_Bones[InBone].Get() : nullptr;
}

SkeletonBoneNode* SkeletonNode::FindBone(const String& InBoneName) const {
    for (const WeakObjectPtr<SkeletonBoneNode>& bone : m_Bones) {
        if (bone.Get() && bone->GetBoneName() == InBoneName) {
            return bone.Get();
        }
    }
    return nullptr;
}

bool SkeletonNode::IsOutOfDate() const {
    Skeleton* skeleton = m_Skeleton.Get();
    return skeleton ? skeleton->GetRevision() != m_BuiltSkeletonRevision : !m_Bones.IsEmpty();
}

void SkeletonNode::ResetToRestPose() {
    Skeleton* skeleton = m_Skeleton.Get();
    if (!skeleton) {
        return;
    }
    for (int32_t i = 0; i < m_Bones.Size() && i < skeleton->GetBoneCount(); i++) {
        if (SkeletonBoneNode* node = m_Bones[i].Get()) {
            const SkeletonBone& bone = skeleton->GetBones()[i];
            node->SetLocalPosition(bone.Position);
            node->SetLocalRotation(bone.Rotation);
            node->SetLocalScale(bone.Scale);
        }
    }
}

void SkeletonNode::CollectBoneNodes(Node& InNode, Array<WeakObjectPtr<SkeletonBoneNode>>& OutBones) const {
    for (uint32_t i = 0; i < InNode.GetChildCount(); i++) {
        Node* child = InNode.GetChild((int32_t)i);
        if (Cast<SkeletonNode>(child)) {
            continue;
        }
        if (SkeletonBoneNode* bone = Cast<SkeletonBoneNode>(child)) {
            OutBones.Add(bone);
        }
        CollectBoneNodes(*child, OutBones);
    }
}

void SkeletonNode::RebuildBones() {
    Array<WeakObjectPtr<SkeletonBoneNode>> stale;
    CollectBoneNodes(*this, stale);
    const auto take = [&stale](const String& InBoneName) -> SkeletonBoneNode* {
        for (int32_t i = 0; i < stale.Size(); i++) {
            SkeletonBoneNode* node = stale[i].Get();
            if (node && !node->IsPendingKill() && node->GetBoneName() == InBoneName) {
                stale.RemoveAt(i);
                return node;
            }
        }
        return nullptr;
    };

    Skeleton* skeleton = m_Skeleton.Get();
    m_Bones.Clear();
    Map<Node*, int32_t> boneSiblings;
    const int32_t boneCount = skeleton ? skeleton->GetBoneCount() : 0;
    for (int32_t i = 0; i < boneCount; i++) {
        const SkeletonBone& bone = skeleton->GetBones()[i];
        Node* parent = bone.Parent >= 0 && bone.Parent < i ? m_Bones[bone.Parent].Get() : nullptr;
        parent = parent ? parent : this;

        SkeletonBoneNode* node = take(bone.Name);
        if (!node) {
            node = Cast<SkeletonBoneNode>(parent->CreateChild(SkeletonBoneNode::StaticClass()));
            if (!node) {
                m_Bones.Add(WeakObjectPtr<SkeletonBoneNode>());
                continue;
            }
            node->SetName(bone.Name);
        } else if (node->GetParent() != parent) {
            node->SetParent(parent, false);
        }

        node->m_BoneName = bone.Name;
        node->m_BoneIndex = i;
        node->SetLocalPosition(bone.Position);
        node->SetLocalRotation(bone.Rotation);
        node->SetLocalScale(bone.Scale);
        node->SetSiblingIndex(boneSiblings[parent]++);
        m_Bones.Add(node);
    }

    for (const WeakObjectPtr<SkeletonBoneNode>& leftover : stale) {
        SkeletonBoneNode* node = leftover.Get();
        if (!node || node->IsPendingKill()) {
            continue;
        }
        if (node->GetWorld()) {
            node->Destroy();
        } else {
            delete node;
        }
    }

    m_BuiltSkeletonRevision = skeleton ? skeleton->GetRevision() : 0;
    m_BonesRevision++;
}
