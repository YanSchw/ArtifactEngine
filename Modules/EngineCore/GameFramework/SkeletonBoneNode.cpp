#include "SkeletonBoneNode.h"
#include "SkeletonNode.h"

SkeletonNode* SkeletonBoneNode::GetSkeletonNode() const {
    for (Node* node = GetParent(); node; node = node->GetParent()) {
        if (SkeletonNode* skeleton = Cast<SkeletonNode>(node)) {
            return skeleton;
        }
    }
    return nullptr;
}
