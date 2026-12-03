#pragma once
#include "Asset.h"
#include "Common/Types.h"
#include "Skeleton.gen.h"

struct SkeletonBone {
    ARTIFACT_STRUCT();

    PROPERTY()
    String Name;

    /** Always lower than the bone's own index, -1 for a root bone. */
    PROPERTY()
    int32_t Parent = -1;

    PROPERTY()
    Vec3 Position = Vec3(0.0f);

    PROPERTY()
    Quat Rotation = Quat(1.0f, 0.0f, 0.0f, 0.0f);

    PROPERTY()
    Vec3 Scale = Vec3(1.0f);

    PROPERTY()
    bool Imported = false;
};

class Skeleton : public Asset {
public:
    ARTIFACT_CLASS();

    static Skeleton* CreateEmpty(const String& InDirectory, const String& InName);

    const Array<SkeletonBone>& GetBones() const { return m_Bones; }
    const SkeletonBone* GetBone(int32_t InBone) const;
    FUNCTION(Pure)
    int32_t GetBoneCount() const { return m_Bones.Size(); }
    FUNCTION(Pure)
    int32_t FindBone(const String& InName) const;
    FUNCTION(Pure)
    String GetBoneName(int32_t InBone) const;
    FUNCTION(Pure)
    bool IsBoneImported(int32_t InBone) const;

    Array<int32_t> GetBonePath(int32_t InBone) const;
    Array<int32_t> GetChildren(int32_t InBone) const;
    bool IsDescendantOf(int32_t InBone, int32_t InAncestor) const;

    int32_t AddBone(const String& InName, int32_t InParent);
    bool RemoveBone(int32_t InBone);
    bool SetBoneName(int32_t InBone, const String& InName);
    void SetBoneRestPose(int32_t InBone, const Vec3& InPosition, const Quat& InRotation, const Vec3& InScale);

    void SetImportedBones(const Array<SkeletonBone>& InBones);

    uint32_t GetRevision() const { return m_Revision; }

protected:
    virtual void Load() override {}
    virtual void Unload() override {}

private:
    String MakeUniqueBoneName(const String& InName, int32_t InIgnore = -1) const;

    PROPERTY()
    Array<SkeletonBone> m_Bones;

    uint32_t m_Revision = 0;
};
