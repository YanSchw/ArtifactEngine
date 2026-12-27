#include "Mesh.h"
#include "Assets/AssetManager.h"
#include "Assets/CollectionAsset.h"
#include "Assets/Material.h"
#include "RHI/Vertex.h"
#include "RHI/VertexBuffer.h"
#include "Core/EngineConfig.h"
#include "Core/EngineSettings.h"
#include "Serialization/ChunkedBinary.h"
#include "Serialization/Compression/MeshQuantizer.h"
#include "Serialization/Assets/MeshImporter.h"
#include "MeshProcessing.h"

Mesh::Mesh() {
}

bool Mesh::ImportSource(ImportedMesh& OutMesh) const {
    if (CollectionAsset* collection = Cast<CollectionAsset>(GetOwner())) {
        if (!collection->ImportMesh(m_SourceMesh, OutMesh)) {
            AE_WARN("'{0}' has no mesh '{1}'", collection->GetSourcePath(), m_SourceMesh);
            return false;
        }
    } else {
        const String path = EngineConfig::ResolveContentPath(m_MeshPath);
        MeshImporter* importer = AssetImporter::Find<MeshImporter>(path);
        if (!importer || !importer->Import(path, OutMesh)) {
            AE_WARN("Importing mesh from file {} was unsuccessful!", path);
            return false;
        }
    }

    if (OutMesh.SubMeshes.IsEmpty()) {
        OutMesh.SubMeshes.Add({ String(), 0, (uint32_t)OutMesh.Indices.Size() });
    }

    Array<Vertex>& vertices = OutMesh.Vertices;
    if (m_NormalMode == MeshNormalMode::Smooth || !MeshProcessing::HasNormals(vertices)) {
        MeshProcessing::GenerateSmoothNormals(vertices, OutMesh.Indices);
    }
    MeshProcessing::ApplyImportTransform(vertices, m_ImportScale, m_ImportOffset);
    return true;
}

MeshImportState Mesh::CaptureImportState() const {
    return { m_MeshPath, m_SourceMesh, m_ImportScale, m_ImportOffset, m_NormalMode, m_Compression };
}

bool Mesh::ImportAsCooked(ImportedMesh& OutMesh) const {
    if (!ImportSource(OutMesh)) {
        return false;
    }
    if (CompressionSettings::Resolve(m_Compression) == MeshCompression::Quantized) {
        ChunkWriter chunkWriter;
        MeshQuantizer::EncodeVertices(OutMesh.Vertices, chunkWriter);
        ChunkReader chunkReader(chunkWriter.GetData());
        MeshQuantizer::DecodeVertices(chunkReader, OutMesh.Vertices);
    }
    return true;
}

void Mesh::BuildVertexBuffer(const ImportedMesh& InMesh) {
    MeshProcessing::ComputeBounds(InMesh.Vertices, m_BoundsCenter, m_BoundsExtents, m_BoundsRadius);

    m_SubMeshes = InMesh.SubMeshes;
    if (InMesh.Vertices.IsEmpty() || InMesh.Indices.IsEmpty()) {
        m_VertexBuffer = nullptr;
        return;
    }
    m_VertexBuffer = VertexBuffer::Create(InMesh.Vertices, InMesh.Indices);
}

void Mesh::SetGeometry(const Array<Vertex>& InVertices, const Array<uint32_t>& InIndices) {
    MeshProcessing::ComputeBounds(InVertices, m_BoundsCenter, m_BoundsExtents, m_BoundsRadius);

    m_SubMeshes.Clear();
    m_SubMeshes.Add({ String(), 0, (uint32_t)InIndices.Size() });
    if (!m_VertexBuffer) {
        m_VertexBuffer = VertexBuffer::CreateDynamic();
    }
    m_VertexBuffer->Update(InVertices.Data(), (uint32_t)(sizeof(Vertex) * InVertices.Size()), InIndices);
}

bool Mesh::ReadGeometry(ImportedMesh& OutMesh) const {
#if defined(AE_PACKAGED)
    int32_t vertexSize, indexSize, subMeshCount;
    MeshCompression compression;
    {
        ChunkReader chunkReader = GetChunkedBinary()->GetChunk(1);
        chunkReader >> vertexSize;
        chunkReader >> indexSize;
        chunkReader >> subMeshCount;
        for (int32_t i = 0; i < subMeshCount; i++) {
            SubMesh subMesh;
            chunkReader >> subMesh.FirstIndex;
            chunkReader >> subMesh.IndexCount;
            OutMesh.SubMeshes.Add(subMesh);
        }
        chunkReader >> compression;
    }
    OutMesh.Vertices.Resize(vertexSize);
    OutMesh.Indices.Resize(indexSize);
    ChunkReader vertexReader = GetChunkedBinary()->GetChunk(2);
    ChunkReader indexReader = GetChunkedBinary()->GetChunk(3);
    if (compression == MeshCompression::Quantized) {
        MeshQuantizer::DecodeVertices(vertexReader, OutMesh.Vertices);
        MeshQuantizer::DecodeIndices(indexReader, OutMesh.Indices);
    } else {
        vertexReader.ReadBytes(OutMesh.Vertices.Data(), sizeof(Vertex) * vertexSize);
        indexReader.ReadBytes(OutMesh.Indices.Data(), sizeof(uint32_t) * indexSize);
    }
    return true;
#else
    return ImportAsCooked(OutMesh);
#endif
}

void Mesh::Load() {
    m_ImportState = CaptureImportState();
    ImportedMesh imported;
    ReadGeometry(imported);
    BuildVertexBuffer(imported);
}

void Mesh::Unload() {
    m_VertexBuffer = nullptr;
}

void Mesh::Reimport() {
    m_ImportState = CaptureImportState();
    ImportedMesh imported;
    if (!ImportAsCooked(imported)) {
        return;
    }
    BuildVertexBuffer(imported);
}

void Mesh::Cook(ChunkedBinary& OutChunkedBinary) {
    Super::Cook(OutChunkedBinary);

    ImportedMesh imported;
    ImportSource(imported);
    const MeshCompression compression = CompressionSettings::Resolve(m_Compression);

    {
        ChunkWriter chunkWriter;
        chunkWriter << (int32_t)imported.Vertices.Size();
        chunkWriter << (int32_t)imported.Indices.Size();
        chunkWriter << (int32_t)imported.SubMeshes.Size();
        for (const SubMesh& subMesh : imported.SubMeshes) {
            chunkWriter << subMesh.FirstIndex;
            chunkWriter << subMesh.IndexCount;
        }
        chunkWriter << compression;
        OutChunkedBinary.AddChunk(1, chunkWriter);
    }
    ChunkWriter vertexWriter;
    ChunkWriter indexWriter;
    if (compression == MeshCompression::Quantized) {
        MeshQuantizer::EncodeVertices(imported.Vertices, vertexWriter);
        MeshQuantizer::EncodeIndices(imported.Indices, indexWriter);
    } else {
        vertexWriter.WriteBytes(imported.Vertices.Data(), sizeof(Vertex) * imported.Vertices.Size());
        indexWriter.WriteBytes(imported.Indices.Data(), sizeof(uint32_t) * imported.Indices.Size());
    }
    OutChunkedBinary.AddChunk(2, vertexWriter);
    OutChunkedBinary.AddChunk(3, indexWriter);
}

bool Mesh::IsLoaded() const {
    return Super::IsLoaded() && GetVertexBuffer() != nullptr;
}

VertexBuffer* Mesh::GetVertexBuffer() const {
    return m_VertexBuffer;
}

Material* Mesh::GetMaterial(int32_t InSlot) const {
    Material* material = GetAssignedMaterial(InSlot);
    return material ? material : Material::GetDefault();
}

Material* Mesh::GetAssignedMaterial(int32_t InSlot) const {
    return InSlot >= 0 && InSlot < m_Materials.Size() ? m_Materials[InSlot].Get() : nullptr;
}

void Mesh::SetMaterial(int32_t InSlot, Material* InMaterial) {
    if (InSlot < 0) {
        return;
    }
    while (m_Materials.Size() <= InSlot) {
        m_Materials.Add(WeakObjectPtr<Material>());
    }
    m_Materials[InSlot] = InMaterial;
}

void Mesh::SetImportSettings(const Vec3& InScale, const Vec3& InOffset, MeshNormalMode InNormalMode) {
    m_ImportScale = InScale;
    m_ImportOffset = InOffset;
    m_NormalMode = InNormalMode;
}
