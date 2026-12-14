#include "NavMeshData.h"
#include "AssetManager.h"
#include "Core/EngineConfig.h"
#include "Core/Log.h"
#include "Platform/FileIO.h"
#include "Serialization/ChunkedBinary.h"
#include <filesystem>

static constexpr uint32_t s_NavMeshChunk = 1;

String NavMeshData::GetObjPath(const String& InAssetPath) {
    return std::filesystem::path(InAssetPath).replace_extension(".obj").generic_string();
}

bool NavMeshData::IsLoaded() const {
    return m_NavMesh != nullptr;
}

void NavMeshData::Load() {
    if (EngineConfig::IsPackagedBuild()) {
        SharedObjectPtr<ChunkedBinary> binary = GetChunkedBinary();
        if (!binary || !binary->HasChunk(s_NavMeshChunk)) {
            return;
        }
        ChunkReader reader = binary->GetChunk(s_NavMeshChunk);
        NavMeshAgentParams agent;
        float voxelSize = 0.0f;
        int32_t vertexCount = 0;
        reader >> agent.Radius >> agent.Height >> agent.MaxSlope >> agent.StepHeight >> voxelSize >> vertexCount;
        Array<Vec3> vertices;
        vertices.Resize(vertexCount);
        if (vertexCount > 0) {
            reader.ReadBytes(&vertices[0], sizeof(Vec3) * vertexCount);
        }
        int32_t polygonCount = 0;
        reader >> polygonCount;
        Array<Array<int32_t>> polygons;
        polygons.Resize(polygonCount);
        for (Array<int32_t>& polygon : polygons) {
            int32_t count = 0;
            reader >> count;
            polygon.Resize(count);
            if (count > 0) {
                reader.ReadBytes(&polygon[0], sizeof(int32_t) * count);
            }
        }
        m_NavMesh = std::make_shared<NavMesh>(agent, voxelSize, std::move(vertices), polygons);
        return;
    }

    const String path = GetObjPath(AssetManager::Get().GetAssetPath(GetId()));
    if (!FileIO::FileExists(path)) {
        AE_WARN("NavMesh '{0}' is missing, bake it again", path);
        return;
    }
    m_NavMesh = NavMesh::FromObj(FileIO::ReadFileToString(path));
}

void NavMeshData::Unload() {
    m_NavMesh = nullptr;
}

void NavMeshData::Cook(ChunkedBinary& OutChunkedBinary) {
    Super::Cook(OutChunkedBinary);

    const String path = GetObjPath(AssetManager::Get().GetAssetPath(GetId()));
    if (!FileIO::FileExists(path)) {
        AE_WARN("NavMesh '{0}' is missing and cooks empty", path);
        return;
    }
    const std::shared_ptr<NavMesh> navMesh = NavMesh::FromObj(FileIO::ReadFileToString(path));
    const NavMeshAgentParams& agent = navMesh->GetAgent();

    ChunkWriter writer;
    writer << agent.Radius << agent.Height << agent.MaxSlope << agent.StepHeight << navMesh->GetVoxelSize();
    writer << (int32_t)navMesh->GetVertices().Size();
    if (!navMesh->GetVertices().IsEmpty()) {
        writer.WriteBytes(&navMesh->GetVertices()[0], sizeof(Vec3) * navMesh->GetVertices().Size());
    }
    writer << (int32_t)navMesh->GetPolygons().Size();
    for (const NavMesh::Polygon& polygon : navMesh->GetPolygons()) {
        writer << (int32_t)polygon.Vertices.Size();
        writer.WriteBytes(&polygon.Vertices[0], sizeof(int32_t) * polygon.Vertices.Size());
    }
    OutChunkedBinary.AddChunk(s_NavMeshChunk, writer);
}

bool NavMeshData::SaveExternalFiles(const String& InAssetPath) const {
    return !m_NavMesh || FileIO::WriteStringToFile(GetObjPath(InAssetPath), m_NavMesh->ToObj());
}

bool NavMeshData::MoveExternalFiles(const String& InOldPath, const String& InNewPath) {
    std::error_code error;
    if (FileIO::FileExists(GetObjPath(InOldPath))) {
        std::filesystem::rename(GetObjPath(InOldPath), GetObjPath(InNewPath), error);
    }
    return !error;
}
