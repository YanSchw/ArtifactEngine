#include "Skeleton.h"
#include "AssetManager.h"

Skeleton* Skeleton::CreateEmpty(const String& InDirectory, const String& InName) {
    Skeleton* skeleton = Cast<Skeleton>(AssetManager::Get().CreateAsset(StaticClass(), InDirectory, InName));
    if (!skeleton) {
        return nullptr;
    }
    skeleton->AddBone("Root", -1);
    AssetManager::Get().SaveAsset(skeleton);
    return skeleton;
}

const SkeletonBone* Skeleton::GetBone(int32_t InBone) const {
    return InBone >= 0 && InBone < m_Bones.Size() ? &m_Bones[InBone] : nullptr;
}

int32_t Skeleton::FindBone(const String& InName) const {
    for (int32_t i = 0; i < m_Bones.Size(); i++) {
        if (m_Bones[i].Name == InName) {
            return i;
        }
    }
    return -1;
}

String Skeleton::GetBoneName(int32_t InBone) const {
    const SkeletonBone* bone = GetBone(InBone);
    return bone ? bone->Name : String();
}

bool Skeleton::IsBoneImported(int32_t InBone) const {
    const SkeletonBone* bone = GetBone(InBone);
    return bone && bone->Imported;
}

Array<int32_t> Skeleton::GetChildren(int32_t InBone) const {
    Array<int32_t> children;
    for (int32_t i = 0; i < m_Bones.Size(); i++) {
        if (m_Bones[i].Parent == InBone) {
            children.Add(i);
        }
    }
    return children;
}

Array<int32_t> Skeleton::GetBonePath(int32_t InBone) const {
    Array<int32_t> path;
    for (int32_t bone = InBone; bone >= 0 && bone < m_Bones.Size(); bone = m_Bones[bone].Parent) {
        path.Insert(0, GetChildren(m_Bones[bone].Parent).IndexOf(bone));
    }
    return path;
}

bool Skeleton::IsDescendantOf(int32_t InBone, int32_t InAncestor) const {
    for (int32_t bone = InBone; bone >= 0 && bone < m_Bones.Size(); bone = m_Bones[bone].Parent) {
        if (bone == InAncestor) {
            return true;
        }
    }
    return false;
}

String Skeleton::MakeUniqueBoneName(const String& InName, int32_t InIgnore) const {
    const String base = InName.empty() ? String("Bone") : InName;
    String name = base;
    const auto taken = [this, InIgnore](const String& InCandidate) {
        const int32_t found = FindBone(InCandidate);
        return found >= 0 && found != InIgnore;
    };
    for (int32_t suffix = 2; taken(name); suffix++) {
        name = base + std::to_string(suffix);
    }
    return name;
}

int32_t Skeleton::AddBone(const String& InName, int32_t InParent) {
    SkeletonBone bone;
    bone.Name = MakeUniqueBoneName(InName);
    bone.Parent = InParent >= 0 && InParent < m_Bones.Size() ? InParent : -1;
    m_Bones.Add(bone);
    m_Revision++;
    return m_Bones.Last();
}

bool Skeleton::RemoveBone(int32_t InBone) {
    if (InBone < 0 || InBone >= m_Bones.Size()) {
        return false;
    }
    if (m_Bones[InBone].Imported) {
        AE_WARN("'{0}' comes from the source file and cannot be removed", m_Bones[InBone].Name);
        return false;
    }

    Array<int32_t> remap;
    Array<SkeletonBone> kept;
    for (int32_t i = 0; i < m_Bones.Size(); i++) {
        const bool removed = !m_Bones[i].Imported && IsDescendantOf(i, InBone);
        remap.Add(removed ? -1 : kept.Size());
        if (!removed) {
            kept.Add(m_Bones[i]);
        }
    }
    for (SkeletonBone& bone : kept) {
        bone.Parent = bone.Parent >= 0 ? remap[bone.Parent] : -1;
    }
    m_Bones = kept;
    m_Revision++;
    return true;
}

bool Skeleton::SetBoneName(int32_t InBone, const String& InName) {
    if (InBone < 0 || InBone >= m_Bones.Size() || m_Bones[InBone].Imported) {
        return false;
    }
    m_Bones[InBone].Name = MakeUniqueBoneName(InName, InBone);
    m_Revision++;
    return true;
}

void Skeleton::SetBoneRestPose(int32_t InBone, const Vec3& InPosition, const Quat& InRotation, const Vec3& InScale) {
    if (InBone < 0 || InBone >= m_Bones.Size()) {
        return;
    }
    SkeletonBone& bone = m_Bones[InBone];
    bone.Position = InPosition;
    bone.Rotation = InRotation;
    bone.Scale = InScale;
    m_Revision++;
}

void Skeleton::SetImportedBones(const Array<SkeletonBone>& InBones) {
    Array<SkeletonBone> bones;
    for (const SkeletonBone& source : InBones) {
        SkeletonBone bone = source;
        bone.Imported = true;
        bones.Add(bone);
    }

    Array<int32_t> remap;
    for (int32_t i = 0; i < m_Bones.Size(); i++) {
        remap.Add(-1);
    }
    for (int32_t i = 0; i < m_Bones.Size(); i++) {
        const SkeletonBone& old = m_Bones[i];
        if (old.Imported) {
            continue;
        }
        SkeletonBone bone = old;
        if (old.Parent >= 0 && m_Bones[old.Parent].Imported) {
            bone.Parent = -1;
            for (int32_t candidate = 0; candidate < InBones.Size(); candidate++) {
                bone.Parent = InBones[candidate].Name == m_Bones[old.Parent].Name ? candidate : bone.Parent;
            }
        } else {
            bone.Parent = old.Parent >= 0 ? remap[old.Parent] : -1;
        }
        remap[i] = bones.Size();
        bones.Add(bone);
    }

    m_Bones = bones;
    for (int32_t i = InBones.Size(); i < m_Bones.Size(); i++) {
        m_Bones[i].Name = MakeUniqueBoneName(m_Bones[i].Name, i);
    }
    m_Revision++;
}
