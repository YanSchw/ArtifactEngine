#include "MeshImporter.h"

static int32_t FindOrAddBone(ImportedMesh& OutMesh, const ImportedMeshBone& InBone) {
    for (int32_t i = 0; i < OutMesh.Bones.Size(); i++) {
        if (OutMesh.Bones[i].Name == InBone.Name) {
            return i;
        }
    }
    OutMesh.Bones.Add(InBone);
    return OutMesh.Bones.Last();
}

static void AppendInfluences(const ImportedMesh& InMesh, ImportedMesh& OutCombined) {
    Array<int32_t> remap;
    for (const ImportedMeshBone& bone : InMesh.Bones) {
        remap.Add(FindOrAddBone(OutCombined, bone));
    }
    if (OutCombined.Skeleton.empty()) {
        OutCombined.Skeleton = InMesh.Skeleton;
    }

    for (int32_t i = 0; i < InMesh.Vertices.Size(); i++) {
        Vec4 indices(0.0f);
        Vec4 weights(0.0f);
        if (InMesh.IsSkinned() && i < InMesh.BoneIndices.Size() && i < InMesh.BoneWeights.Size()) {
            weights = InMesh.BoneWeights[i];
            for (int32_t influence = 0; influence < 4; influence++) {
                const int32_t bone = (int32_t)InMesh.BoneIndices[i][influence];
                indices[influence] = bone >= 0 && bone < remap.Size() ? (float)remap[bone] : 0.0f;
            }
        }
        OutCombined.BoneIndices.Add(indices);
        OutCombined.BoneWeights.Add(weights);
    }
}

ImportedMesh ImportedMesh::Combine(const Array<ImportedMesh>& InMeshes, const String& InName) {
    Array<String> slotNames;
    Array<Array<uint32_t>> slotIndices;

    bool skinned = false;
    for (const ImportedMesh& mesh : InMeshes) {
        skinned = skinned || mesh.IsSkinned();
    }

    ImportedMesh combined;
    combined.Name = InName;
    for (const ImportedMesh& mesh : InMeshes) {
        const uint32_t baseVertex = (uint32_t)combined.Vertices.Size();
        combined.Vertices += mesh.Vertices;
        if (skinned) {
            AppendInfluences(mesh, combined);
        }

        for (const SubMesh& subMesh : mesh.SubMeshes) {
            int32_t slot = slotNames.IndexOf(subMesh.Name);
            if (slot < 0) {
                slot = slotNames.Size();
                slotNames.Add(subMesh.Name);
                slotIndices.Add(Array<uint32_t>());
            }
            for (uint32_t i = subMesh.FirstIndex; i < subMesh.FirstIndex + subMesh.IndexCount; i++) {
                slotIndices[slot].Add(baseVertex + mesh.Indices[i]);
            }
        }
    }

    for (int32_t slot = 0; slot < slotNames.Size(); slot++) {
        combined.SubMeshes.Add({ slotNames[slot], (uint32_t)combined.Indices.Size(), (uint32_t)slotIndices[slot].Size() });
        combined.Indices += slotIndices[slot];
    }
    return combined;
}
