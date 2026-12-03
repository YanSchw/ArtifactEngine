#pragma once
#include "Asset.h"
#include "Mesh.h"
#include "Common/Types.h"
#include "Object/Pointer.h"
#include "SkeletalMesh.gen.h"

class Material;
class Skeleton;
class VertexBuffer;
struct ImportedMesh;
struct SkeletalVertex;

struct SkeletalMeshBone {
    String Name;
    Mat4 InverseBindMatrix = Mat4(1.0f);
};

class SkeletalMesh : public Asset {
public:
    ARTIFACT_CLASS();

protected:
    virtual void Load() override;
    virtual void Unload() override;
    virtual void Cook(class ChunkedBinary& OutChunkedBinary) override;

public:
    virtual bool IsLoaded() const override;
    VertexBuffer* GetVertexBuffer() const { return m_VertexBuffer.Get(); }
    const Array<SubMesh>& GetSubMeshes() const { return m_SubMeshes; }
    const Array<SkeletalMeshBone>& GetBones() const { return m_Bones; }

    FUNCTION(Pure)
    Skeleton* GetSkeleton() const;
    void SetSkeleton(Skeleton* InSkeleton);

    FUNCTION(Pure)
    Material* GetMaterial(int32_t InSlot = 0) const;
    FUNCTION(Pure)
    Material* GetAssignedMaterial(int32_t InSlot) const;
    void SetMaterial(int32_t InSlot, Material* InMaterial);

    FUNCTION(Pure)
    Vec3 GetBoundsCenter() const { return m_BoundsCenter; }
    FUNCTION(Pure)
    float GetBoundsRadius() const { return m_BoundsRadius; }
    FUNCTION(Pure)
    Vec3 GetBoundsExtents() const { return m_BoundsExtents; }

    void SetNormalMode(MeshNormalMode InNormalMode) { m_NormalMode = InNormalMode; }
    void SetSourceMesh(const String& InName) { m_SourceMesh = InName; }

    void Reimport();
    uint32_t GetRevision() const { return m_Revision; }

private:
    bool ImportSource(Array<SkeletalVertex>& OutVertices, Array<uint32_t>& OutIndices, Array<SubMesh>& OutSubMeshes,
                      Array<SkeletalMeshBone>& OutBones) const;
    void Build(const Array<SkeletalVertex>& InVertices, const Array<uint32_t>& InIndices);

    SharedObjectPtr<VertexBuffer> m_VertexBuffer = nullptr;
    Array<SubMesh> m_SubMeshes;
    Array<SkeletalMeshBone> m_Bones;
    Vec3 m_BoundsCenter = Vec3(0.0f);
    Vec3 m_BoundsExtents = Vec3(1.0f);
    float m_BoundsRadius = 1.0f;
    uint32_t m_Revision = 0;

    PROPERTY()
    String m_SourceMesh;

    PROPERTY()
    WeakObjectPtr<Skeleton> m_Skeleton;

    PROPERTY()
    Array<WeakObjectPtr<Material>> m_Materials;

    PROPERTY()
    MeshNormalMode m_NormalMode = MeshNormalMode::Import;
};
