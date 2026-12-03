#pragma once
#include "MeshImporter.h"
#include "Common/Types.h"
#include "CollectionImporter.gen.h"

struct ImportedMaterial {
    String Name;
    Vec4 BaseColor = Vec4(1.0f);
    /** Index into ImportedCollection::Textures, -1 for none. */
    int32_t BaseColorTexture = -1;
};

/** Either a file next to the source, or bytes the source embeds. */
struct ImportedTexture {
    String Name;
    String FilePath;
    Array<byte> EmbeddedData;
    String EmbeddedExtension;
};

struct ImportedBone {
    String Name;
    int32_t Parent = -1;
    Vec3 Position = Vec3(0.0f);
    Quat Rotation = Quat(1.0f, 0.0f, 0.0f, 0.0f);
    Vec3 Scale = Vec3(1.0f);
};

struct ImportedSkeleton {
    String Name;
    Array<ImportedBone> Bones;
};

template<typename T>
struct ImportedAnimationKey {
    float Time = 0.0f;
    T Value;
};

struct ImportedAnimationChannel {
    String Bone;
    Mat4 ParentTransform = Mat4(1.0f);
    Array<ImportedAnimationKey<Vec3>> Positions;
    Array<ImportedAnimationKey<Quat>> Rotations;
    Array<ImportedAnimationKey<Vec3>> Scales;
};

struct ImportedAnimation {
    String Name;
    String Skeleton;
    float Duration = 0.0f;
    Array<ImportedAnimationChannel> Channels;
};

struct ImportedCollection {
    Array<ImportedMesh> Meshes;
    Array<ImportedMaterial> Materials;
    Array<ImportedTexture> Textures;
    Array<ImportedSkeleton> Skeletons;
    Array<ImportedAnimation> Animations;
    /** Every file the import read, the source itself included. */
    Array<String> SourceFiles;
};

/** Reads a whole scene: one mesh per geometry object, the materials they use and their textures. */
class CollectionImporter : public AssetImporter {
public:
    ARTIFACT_CLASS();

    virtual bool Import(const String& InFilePath, ImportedCollection& OutCollection) = 0;
};
