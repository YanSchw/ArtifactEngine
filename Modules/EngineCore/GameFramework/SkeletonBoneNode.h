#pragma once
#include "Node3D.h"
#include "SkeletonBoneNode.gen.h"

class SkeletonNode;

class SkeletonBoneNode : public Node3D {
public:
    ARTIFACT_CLASS();

    FUNCTION(Pure)
    const String& GetBoneName() const { return m_BoneName; }
    FUNCTION(Pure)
    int32_t GetBoneIndex() const { return m_BoneIndex; }
    FUNCTION(Pure)
    SkeletonNode* GetSkeletonNode() const;

private:
    String m_BoneName;
    int32_t m_BoneIndex = -1;

    friend class SkeletonNode;
};
