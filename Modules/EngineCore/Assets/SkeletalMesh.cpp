#include "SkeletalMesh.h"
#include "AssetManager.h"
#include "CollectionAsset.h"
#include "Material.h"
#include "MeshProcessing.h"
#include "Skeleton.h"
#include "Rendering/Skinning.h"
#include "Rendering/Vertex.h"
#include "Rendering/VertexBuffer.h"
#include "Core/EngineConfig.h"
#include "Serialization/ChunkedBinary.h"
#include "Serialization/Assets/MeshImporter.h"

#include <glm/gtc/matrix_transform.hpp>

bool SkeletalMesh::ImportSource(Array<SkeletalVertex>& OutVertices, Array<uint32_t>& OutIndices, Array<SubMesh>& OutSubMeshes,
                                Array<SkeletalMeshBone>& OutBones) const {
    CollectionAsset* collection = Cast<CollectionAsset>(GetOwner());
    ImportedMesh imported;
    if (!collection || !collection->ImportMesh(m_SourceMesh, imported)) {
        AE_WARN("Skeletal mesh '{0}' has no source mesh '{1}'", GetDisplayName(), m_SourceMesh);
        return false;
    }

    OutVertices.Clear();
    for (int32_t i = 0; i < imported.Vertices.Size(); i++) {
        SkeletalVertex vertex(imported.Vertices[i]);
        if (i < imported.BoneIndices.Size() && i < imported.BoneWeights.Size()) {
            vertex.BoneIndices = imported.BoneIndices[i];
            vertex.BoneWeights = imported.BoneWeights[i];
        }
        Skinning::NormalizeInfluences(vertex.BoneIndices, vertex.BoneWeights);
        OutVertices.Add(vertex);
    }
    OutIndices = imported.Indices;
    OutSubMeshes = imported.SubMeshes;
    if (OutSubMeshes.IsEmpty()) {
        OutSubMeshes.Add({ String(), 0, (uint32_t)OutIndices.Size() });
    }

    if (m_NormalMode == MeshNormalMode::Smooth || !MeshProcessing::HasNormals(OutVertices)) {
        MeshProcessing::GenerateSmoothNormals(OutVertices, OutIndices);
    }
    const CollectionMeshSettings& settings = collection->GetImportSettings().Meshes;
    MeshProcessing::ApplyImportTransform(OutVertices, settings.Scale, settings.Offset);

    const Mat4 toSource = glm::inverse(glm::scale(glm::translate(Mat4(1.0f), settings.Offset), settings.Scale));
    OutBones.Clear();
    for (const ImportedMeshBone& bone : imported.Bones) {
        OutBones.Add({ bone.Name, bone.InverseBindMatrix * toSource });
    }
    if (OutBones.Size() > Skinning::MaxBones) {
        AE_WARN("Skeletal mesh '{0}' is bound to {1} bones; only the first {2} move it", GetDisplayName(),
                OutBones.Size(), Skinning::MaxBones);
    }
    return true;
}

void SkeletalMesh::Build(const Array<SkeletalVertex>& InVertices, const Array<uint32_t>& InIndices) {
    MeshProcessing::ComputeBounds(InVertices, m_BoundsCenter, m_BoundsExtents, m_BoundsRadius);
    m_VertexBuffer = InVertices.IsEmpty() || InIndices.IsEmpty()
        ? nullptr
        : VertexBuffer::Create(InVertices.Data(), (uint32_t)(sizeof(SkeletalVertex) * InVertices.Size()), InIndices);
    m_Revision++;
}

void SkeletalMesh::Load() {
    Array<SkeletalVertex> vertices;
    Array<uint32_t> indices;
#if defined(AE_PACKAGED)
    int32_t vertexCount = 0, indexCount = 0, subMeshCount = 0, boneCount = 0;
    {
        ChunkReader reader = GetChunkedBinary()->GetChunk(1);
        reader >> vertexCount;
        reader >> indexCount;
        reader >> subMeshCount;
        m_SubMeshes.Clear();
        for (int32_t i = 0; i < subMeshCount; i++) {
            SubMesh subMesh;
            reader >> subMesh.FirstIndex;
            reader >> subMesh.IndexCount;
            m_SubMeshes.Add(subMesh);
        }
        reader >> boneCount;
        m_Bones.Clear();
        for (int32_t i = 0; i < boneCount; i++) {
            SkeletalMeshBone bone;
            reader >> bone.Name;
            reader.ReadBytes(&bone.InverseBindMatrix, sizeof(Mat4));
            m_Bones.Add(bone);
        }
    }
    vertices.Resize(vertexCount);
    indices.Resize(indexCount);
    GetChunkedBinary()->GetChunk(2).ReadBytes(vertices.Data(), sizeof(SkeletalVertex) * vertexCount);
    GetChunkedBinary()->GetChunk(3).ReadBytes(indices.Data(), sizeof(uint32_t) * indexCount);
#else
    ImportSource(vertices, indices, m_SubMeshes, m_Bones);
#endif
    Build(vertices, indices);
}

void SkeletalMesh::Unload() {
    m_VertexBuffer = nullptr;
}

void SkeletalMesh::Reimport() {
    Array<SkeletalVertex> vertices;
    Array<uint32_t> indices;
    if (ImportSource(vertices, indices, m_SubMeshes, m_Bones)) {
        Build(vertices, indices);
    }
}

void SkeletalMesh::Cook(ChunkedBinary& OutChunkedBinary) {
    Super::Cook(OutChunkedBinary);

    Array<SkeletalVertex> vertices;
    Array<uint32_t> indices;
    Array<SubMesh> subMeshes;
    Array<SkeletalMeshBone> bones;
    ImportSource(vertices, indices, subMeshes, bones);

    ChunkWriter header;
    header << (int32_t)vertices.Size();
    header << (int32_t)indices.Size();
    header << (int32_t)subMeshes.Size();
    for (const SubMesh& subMesh : subMeshes) {
        header << subMesh.FirstIndex;
        header << subMesh.IndexCount;
    }
    header << (int32_t)bones.Size();
    for (const SkeletalMeshBone& bone : bones) {
        header << bone.Name;
        header.WriteBytes(&bone.InverseBindMatrix, sizeof(Mat4));
    }
    OutChunkedBinary.AddChunk(1, header);

    ChunkWriter vertexWriter;
    vertexWriter.WriteBytes(vertices.Data(), sizeof(SkeletalVertex) * vertices.Size());
    OutChunkedBinary.AddChunk(2, vertexWriter);

    ChunkWriter indexWriter;
    indexWriter.WriteBytes(indices.Data(), sizeof(uint32_t) * indices.Size());
    OutChunkedBinary.AddChunk(3, indexWriter);
}

bool SkeletalMesh::IsLoaded() const {
    return Super::IsLoaded() && m_VertexBuffer.Get() != nullptr;
}

Skeleton* SkeletalMesh::GetSkeleton() const {
    return m_Skeleton.Get();
}

void SkeletalMesh::SetSkeleton(Skeleton* InSkeleton) {
    m_Skeleton = InSkeleton;
}

Material* SkeletalMesh::GetMaterial(int32_t InSlot) const {
    Material* material = GetAssignedMaterial(InSlot);
    return material ? material : Material::GetDefault();
}

Material* SkeletalMesh::GetAssignedMaterial(int32_t InSlot) const {
    return InSlot >= 0 && InSlot < m_Materials.Size() ? m_Materials[InSlot].Get() : nullptr;
}

void SkeletalMesh::SetMaterial(int32_t InSlot, Material* InMaterial) {
    if (InSlot < 0) {
        return;
    }
    while (m_Materials.Size() <= InSlot) {
        m_Materials.Add(WeakObjectPtr<Material>());
    }
    m_Materials[InSlot] = InMaterial;
}
