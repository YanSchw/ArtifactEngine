#include "AssimpCollectionImporter.h"
#include "Rendering/Skinning.h"

#include <assimp/DefaultIOSystem.h>
#include <assimp/Importer.hpp>
#include <assimp/config.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/matrix_decompose.hpp>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <unordered_map>
#include <unordered_set>

namespace fs = std::filesystem;

namespace {

/** A source is often more than one file (.gltf + .bin, .obj + .mtl), and every one of them is
 *  needed again whenever the source is reimported. */
class RecordingIOSystem : public Assimp::IOSystem {
public:
    explicit RecordingIOSystem(Array<String>& OutFiles) : m_Files(OutFiles) {}

    bool Exists(const char* InFile) const override { return m_Default.Exists(InFile); }
    char getOsSeparator() const override { return m_Default.getOsSeparator(); }
    bool ComparePaths(const char* InA, const char* InB) const override { return m_Default.ComparePaths(InA, InB); }
    void Close(Assimp::IOStream* InStream) override { m_Default.Close(InStream); }

    Assimp::IOStream* Open(const char* InFile, const char* InMode) override {
        Assimp::IOStream* stream = m_Default.Open(InFile, InMode);
        const String path = fs::absolute(InFile).lexically_normal().string();
        if (stream && !m_Files.Contains(path)) {
            m_Files.Add(path);
        }
        return stream;
    }

private:
    Array<String>& m_Files;
    Assimp::DefaultIOSystem m_Default;
};

String UniqueName(const String& InName, const String& InFallback, Array<String>& InOutTaken) {
    const String base = InName.empty() ? InFallback : InName;
    String name = base;
    for (int32_t suffix = 2; InOutTaken.Contains(name); suffix++) {
        name = base + std::to_string(suffix);
    }
    InOutTaken.Add(name);
    return name;
}

Vec3 ToVec3(const aiVector3D& InVector) {
    return Vec3(InVector.x, InVector.y, InVector.z);
}

Quat ToQuat(const aiQuaternion& InQuaternion) {
    return Quat(InQuaternion.w, InQuaternion.x, InQuaternion.y, InQuaternion.z);
}

Mat4 ToMat4(const aiMatrix4x4& InMatrix) {
    return glm::transpose(glm::make_mat4(&InMatrix.a1));
}

aiMatrix4x4 GetGlobalTransform(const aiNode* InNode) {
    return InNode ? GetGlobalTransform(InNode->mParent) * InNode->mTransformation : aiMatrix4x4();
}

struct RigBone {
    int32_t Skeleton = -1;
    int32_t Index = -1;
};

struct SceneReader {
    const aiScene& Scene;
    fs::path SourceDir;
    ImportedCollection& Out;
    Array<String> TextureKeys;
    Array<String> TextureNames;
    Array<String> MeshNames;
    std::unordered_map<const aiNode*, RigBone> RigBones;
    std::unordered_map<const aiNode*, Mat4> BindPoses;

    const RigBone* FindRigBone(const aiNode* InNode) const {
        const auto found = RigBones.find(InNode);
        return found != RigBones.end() ? &found->second : nullptr;
    }

    const aiNode* FindNode(const aiString& InName) const {
        return InName.length > 0 ? Scene.mRootNode->FindNode(InName) : nullptr;
    }

    void ReadSkeletons() {
        std::unordered_set<const aiNode*> bones;
        for (uint32_t i = 0; i < Scene.mNumMeshes; i++) {
            const aiMesh& mesh = *Scene.mMeshes[i];
            for (uint32_t bone = 0; bone < mesh.mNumBones; bone++) {
                if (const aiNode* node = FindNode(mesh.mBones[bone]->mName)) {
                    bones.insert(node);
                }
            }
        }
        for (uint32_t i = 0; i < Scene.mNumAnimations; i++) {
            const aiAnimation& animation = *Scene.mAnimations[i];
            for (uint32_t channel = 0; channel < animation.mNumChannels; channel++) {
                if (const aiNode* node = FindNode(animation.mChannels[channel]->mNodeName)) {
                    bones.insert(node);
                }
            }
        }
        bones.erase(Scene.mRootNode);
        if (bones.empty()) {
            return;
        }

        std::unordered_set<const aiNode*> rig;
        MarkRig(Scene.mRootNode, false, bones, rig);
        CollectBindPoses(Scene.mRootNode);

        Array<const aiNode*> parents;
        Array<String> names;
        CollectRigRoots(Scene.mRootNode, rig, parents, names);
    }

    void CollectBindPoses(const aiNode* InNode) {
        const Mat4 meshToScene = ToMat4(GetGlobalTransform(InNode));
        for (uint32_t i = 0; i < InNode->mNumMeshes; i++) {
            const aiMesh& mesh = *Scene.mMeshes[InNode->mMeshes[i]];
            for (uint32_t bone = 0; bone < mesh.mNumBones; bone++) {
                if (const aiNode* node = FindNode(mesh.mBones[bone]->mName)) {
                    BindPoses.try_emplace(node, meshToScene * glm::inverse(ToMat4(mesh.mBones[bone]->mOffsetMatrix)));
                }
            }
        }
        for (uint32_t i = 0; i < InNode->mNumChildren; i++) {
            CollectBindPoses(InNode->mChildren[i]);
        }
    }

    Mat4 GetBindPose(const aiNode* InNode) const {
        if (!InNode) {
            return Mat4(1.0f);
        }
        const auto found = BindPoses.find(InNode);
        return found != BindPoses.end() ? found->second : GetBindPose(InNode->mParent) * ToMat4(InNode->mTransformation);
    }

    bool MarkRig(const aiNode* InNode, bool InBelowBone, const std::unordered_set<const aiNode*>& InBones,
                 std::unordered_set<const aiNode*>& OutRig) {
        const bool isBone = InBones.count(InNode) > 0;
        bool boneBelow = false;
        for (uint32_t i = 0; i < InNode->mNumChildren; i++) {
            boneBelow = MarkRig(InNode->mChildren[i], InBelowBone || isBone, InBones, OutRig) || boneBelow;
        }
        if (isBone || (InBelowBone && boneBelow)) {
            OutRig.insert(InNode);
        }
        return isBone || boneBelow;
    }

    void CollectRigRoots(const aiNode* InNode, const std::unordered_set<const aiNode*>& InRig, Array<const aiNode*>& InOutParents,
                         Array<String>& InOutNames) {
        for (uint32_t i = 0; i < InNode->mNumChildren; i++) {
            const aiNode* child = InNode->mChildren[i];
            if (!InRig.count(child)) {
                CollectRigRoots(child, InRig, InOutParents, InOutNames);
                continue;
            }

            int32_t skeleton = InOutParents.IndexOf(InNode);
            if (skeleton < 0) {
                const String parentName = InNode != Scene.mRootNode ? String(InNode->mName.C_Str()) : String();
                ImportedSkeleton added;
                added.Name = UniqueName(parentName.empty() ? String(child->mName.C_Str()) : parentName, "Skeleton", InOutNames);
                Out.Skeletons.Add(added);
                InOutParents.Add(InNode);
                skeleton = Out.Skeletons.Last();
            }
            AddBone(child, -1, skeleton, InRig);
        }
    }

    void AddBone(const aiNode* InNode, int32_t InParent, int32_t InSkeleton, const std::unordered_set<const aiNode*>& InRig) {
        const Mat4 local = InParent < 0 ? GetBindPose(InNode) : glm::inverse(GetBindPose(InNode->mParent)) * GetBindPose(InNode);

        ImportedSkeleton& skeleton = Out.Skeletons[InSkeleton];
        ImportedBone bone;
        bone.Name = InNode->mName.C_Str();
        bone.Parent = InParent;
        Vec3 skew;
        Vec4 perspective;
        glm::decompose(local, bone.Scale, bone.Rotation, bone.Position, skew, perspective);
        bone.Rotation = glm::normalize(bone.Rotation);
        skeleton.Bones.Add(bone);

        const int32_t index = skeleton.Bones.Last();
        RigBones[InNode] = RigBone{ InSkeleton, index };
        for (uint32_t i = 0; i < InNode->mNumChildren; i++) {
            if (InRig.count(InNode->mChildren[i])) {
                AddBone(InNode->mChildren[i], index, InSkeleton, InRig);
            }
        }
    }

    void ReadAnimations() {
        Array<String> names;
        for (uint32_t i = 0; i < Scene.mNumAnimations; i++) {
            const aiAnimation& source = *Scene.mAnimations[i];
            const double ticksPerSecond = source.mTicksPerSecond > 0.0 ? source.mTicksPerSecond : 25.0;

            ImportedAnimation animation;
            animation.Name = UniqueName(source.mName.C_Str(), "Animation", names);
            animation.Duration = (float)(source.mDuration / ticksPerSecond);

            std::unordered_map<int32_t, int32_t> votes;
            for (uint32_t c = 0; c < source.mNumChannels; c++) {
                const aiNodeAnim& sourceChannel = *source.mChannels[c];
                const aiNode* node = FindNode(sourceChannel.mNodeName);
                const RigBone* bone = FindRigBone(node);
                if (!bone) {
                    continue;
                }
                votes[bone->Skeleton]++;

                aiVector3D restScale;
                aiQuaternion restRotation;
                aiVector3D restPosition;
                node->mTransformation.Decompose(restScale, restRotation, restPosition);

                ImportedAnimationChannel channel;
                channel.Bone = node->mName.C_Str();
                if (!FindRigBone(node->mParent)) {
                    channel.ParentTransform = ToMat4(GetGlobalTransform(node->mParent));
                }
                for (uint32_t k = 0; k < sourceChannel.mNumPositionKeys; k++) {
                    const aiVectorKey& key = sourceChannel.mPositionKeys[k];
                    channel.Positions.Add({ (float)(key.mTime / ticksPerSecond), ToVec3(key.mValue) });
                }
                for (uint32_t k = 0; k < sourceChannel.mNumRotationKeys; k++) {
                    const aiQuatKey& key = sourceChannel.mRotationKeys[k];
                    channel.Rotations.Add({ (float)(key.mTime / ticksPerSecond), glm::normalize(ToQuat(key.mValue)) });
                }
                for (uint32_t k = 0; k < sourceChannel.mNumScalingKeys; k++) {
                    const aiVectorKey& key = sourceChannel.mScalingKeys[k];
                    channel.Scales.Add({ (float)(key.mTime / ticksPerSecond), ToVec3(key.mValue) });
                }
                if (channel.Positions.IsEmpty()) {
                    channel.Positions.Add({ 0.0f, ToVec3(restPosition) });
                }
                if (channel.Rotations.IsEmpty()) {
                    channel.Rotations.Add({ 0.0f, glm::normalize(ToQuat(restRotation)) });
                }
                if (channel.Scales.IsEmpty()) {
                    channel.Scales.Add({ 0.0f, ToVec3(restScale) });
                }
                animation.Channels.Add(channel);
            }

            int32_t skeleton = -1;
            int32_t mostVotes = 0;
            for (const auto& [candidate, count] : votes) {
                if (count > mostVotes || (count == mostVotes && candidate < skeleton)) {
                    skeleton = candidate;
                    mostVotes = count;
                }
            }
            if (skeleton < 0) {
                continue;
            }
            animation.Skeleton = Out.Skeletons[skeleton].Name;
            animation.Channels.Filter([this, skeleton](const ImportedAnimationChannel& InChannel) {
                const RigBone* bone = FindRigBone(Scene.mRootNode->FindNode(InChannel.Bone.c_str()));
                return bone && bone->Skeleton == skeleton;
            });
            Out.Animations.Add(animation);
        }
    }

    const aiNode* FindRigidBone(const aiNode* InNode) const {
        for (const aiNode* node = InNode; node; node = node->mParent) {
            if (FindRigBone(node)) {
                return node;
            }
        }
        return nullptr;
    }

    static int32_t FindOrAddMeshBone(ImportedMesh& OutMesh, const String& InName, const Mat4& InInverseBindMatrix) {
        for (int32_t i = 0; i < OutMesh.Bones.Size(); i++) {
            if (OutMesh.Bones[i].Name == InName) {
                return i;
            }
        }
        OutMesh.Bones.Add({ InName, InInverseBindMatrix });
        return OutMesh.Bones.Last();
    }

    void AppendSkin(const aiMesh& InMesh, const aiNode& InNode, const aiMatrix4x4& InTransform, uint32_t InBaseVertex,
                    ImportedMesh& OutMesh) const {
        while (OutMesh.BoneIndices.Size() < OutMesh.Vertices.Size()) {
            OutMesh.BoneIndices.Add(Vec4(0.0f));
            OutMesh.BoneWeights.Add(Vec4(0.0f));
        }

        const Mat4 meshToScene = ToMat4(InTransform);
        const Mat4 sceneToMesh = glm::inverse(meshToScene);
        const auto useSkeleton = [this, &OutMesh](const aiNode* InBoneNode) {
            const RigBone* bone = FindRigBone(InBoneNode);
            if (bone && OutMesh.Skeleton.empty()) {
                OutMesh.Skeleton = Out.Skeletons[bone->Skeleton].Name;
            }
        };

        if (InMesh.mNumBones == 0) {
            const aiNode* rigid = FindRigidBone(&InNode);
            if (!rigid) {
                return;
            }
            useSkeleton(rigid);
            const Mat4 inverseBind = glm::inverse(ToMat4(GetGlobalTransform(rigid)));
            const int32_t bone = FindOrAddMeshBone(OutMesh, rigid->mName.C_Str(), inverseBind);
            for (uint32_t i = 0; i < InMesh.mNumVertices; i++) {
                OutMesh.BoneIndices[InBaseVertex + i] = Vec4((float)bone, 0.0f, 0.0f, 0.0f);
                OutMesh.BoneWeights[InBaseVertex + i] = Vec4(1.0f, 0.0f, 0.0f, 0.0f);
            }
            return;
        }

        for (uint32_t b = 0; b < InMesh.mNumBones; b++) {
            const aiBone& source = *InMesh.mBones[b];
            useSkeleton(FindNode(source.mName));
            const int32_t bone = FindOrAddMeshBone(OutMesh, source.mName.C_Str(), ToMat4(source.mOffsetMatrix) * sceneToMesh);
            for (uint32_t w = 0; w < source.mNumWeights; w++) {
                const uint32_t vertex = InBaseVertex + source.mWeights[w].mVertexId;
                if (vertex < (uint32_t)OutMesh.Vertices.Size()) {
                    Skinning::AddInfluence(OutMesh.BoneIndices[vertex], OutMesh.BoneWeights[vertex], bone, source.mWeights[w].mWeight);
                }
            }
        }
    }

    int32_t AddTexture(const String& InPath, const String& InFallbackName) {
        String key = InPath;
        std::replace(key.begin(), key.end(), '\\', '/');
        if (const int32_t existing = TextureKeys.IndexOf(key); existing >= 0) {
            return existing;
        }

        ImportedTexture texture;
        if (const aiTexture* embedded = Scene.GetEmbeddedTexture(InPath.c_str())) {
            if (embedded->mHeight != 0) {
                AE_WARN("Skipping the uncompressed embedded texture '{0}'", InPath);
                return -1;
            }
            const String fileName = embedded->mFilename.length > 0 ? fs::path(embedded->mFilename.C_Str()).stem().string() : String();
            texture.Name = UniqueName(fileName, InFallbackName, TextureNames);
            texture.EmbeddedData.Resize(embedded->mWidth);
            std::memcpy(texture.EmbeddedData.Data(), embedded->pcData, embedded->mWidth);
            texture.EmbeddedExtension = "." + String(embedded->achFormatHint);
        } else {
            fs::path file = fs::path(key).is_absolute() ? fs::path(key) : SourceDir / key;
            // Paths written on the artist's machine rarely exist anywhere else; the file next to the source often does.
            if (!fs::exists(file)) {
                file = SourceDir / fs::path(key).filename();
            }
            if (!fs::exists(file)) {
                AE_WARN("Texture '{0}' was not found next to the source", InPath);
                return -1;
            }
            texture.Name = UniqueName(file.stem().string(), InFallbackName, TextureNames);
            texture.FilePath = file.lexically_normal().string();
            if (!Out.SourceFiles.Contains(texture.FilePath)) {
                Out.SourceFiles.Add(texture.FilePath);
            }
        }

        TextureKeys.Add(key);
        Out.Textures.Add(texture);
        return Out.Textures.Size() - 1;
    }

    void ReadMaterials() {
        Array<String> names;
        for (uint32_t i = 0; i < Scene.mNumMaterials; i++) {
            const aiMaterial& source = *Scene.mMaterials[i];

            ImportedMaterial material;
            material.Name = UniqueName(source.GetName().C_Str(), "Material", names);

            aiColor4D color;
            if (source.Get(AI_MATKEY_BASE_COLOR, color) == AI_SUCCESS || source.Get(AI_MATKEY_COLOR_DIFFUSE, color) == AI_SUCCESS) {
                material.BaseColor = Vec4(color.r, color.g, color.b, color.a);
            }

            aiString texturePath;
            if (source.GetTexture(aiTextureType_BASE_COLOR, 0, &texturePath) == AI_SUCCESS ||
                source.GetTexture(aiTextureType_DIFFUSE, 0, &texturePath) == AI_SUCCESS) {
                material.BaseColorTexture = AddTexture(texturePath.C_Str(), material.Name + "_BaseColor");
            }
            Out.Materials.Add(material);
        }
    }

    void AppendSubMesh(const aiMesh& InMesh, const aiNode& InNode, const aiMatrix4x4& InTransform, ImportedMesh& OutMesh) const {
        const aiMatrix3x3 normalMatrix = aiMatrix3x3(InTransform).Inverse().Transpose();
        const uint32_t baseVertex = (uint32_t)OutMesh.Vertices.Size();
        for (uint32_t i = 0; i < InMesh.mNumVertices; i++) {
            Vertex vertex{};
            vertex.Position = ToVec3(InTransform * InMesh.mVertices[i]);
            vertex.Color = InMesh.HasVertexColors(0)
                ? Vec3(InMesh.mColors[0][i].r, InMesh.mColors[0][i].g, InMesh.mColors[0][i].b)
                : Vec3(1.0f);
            vertex.TexCoord = InMesh.HasTextureCoords(0)
                ? Vec2(InMesh.mTextureCoords[0][i].x, InMesh.mTextureCoords[0][i].y)
                : Vec2(0.0f);
            vertex.Normal = InMesh.HasNormals() ? ToVec3(normalMatrix * InMesh.mNormals[i]) : Vec3(0.0f);
            OutMesh.Vertices.Add(vertex);
        }

        SubMesh subMesh;
        subMesh.Name = Out.Materials[InMesh.mMaterialIndex].Name;
        subMesh.FirstIndex = (uint32_t)OutMesh.Indices.Size();
        for (uint32_t i = 0; i < InMesh.mNumFaces; i++) {
            const aiFace& face = InMesh.mFaces[i];
            for (uint32_t corner = 0; corner < face.mNumIndices; corner++) {
                OutMesh.Indices.Add(baseVertex + face.mIndices[corner]);
            }
        }
        subMesh.IndexCount = (uint32_t)OutMesh.Indices.Size() - subMesh.FirstIndex;
        OutMesh.SubMeshes.Add(subMesh);

        if (InMesh.mNumBones > 0 || FindRigidBone(&InNode)) {
            AppendSkin(InMesh, InNode, InTransform, baseVertex, OutMesh);
        }
    }

    /** One mesh per node with geometry, baked into the space of the scene root. */
    void ReadNode(const aiNode& InNode, const aiMatrix4x4& InParentTransform) {
        const aiMatrix4x4 transform = InParentTransform * InNode.mTransformation;

        ImportedMesh mesh;
        for (uint32_t i = 0; i < InNode.mNumMeshes; i++) {
            const aiMesh& source = *Scene.mMeshes[InNode.mMeshes[i]];
            if ((source.mPrimitiveTypes & ~aiPrimitiveType_NGONEncodingFlag) == aiPrimitiveType_TRIANGLE) {
                AppendSubMesh(source, InNode, transform, mesh);
            }
        }
        if (mesh.IsSkinned()) {
            while (mesh.BoneIndices.Size() < mesh.Vertices.Size()) {
                mesh.BoneIndices.Add(Vec4(0.0f));
                mesh.BoneWeights.Add(Vec4(0.0f));
            }
        }
        if (!mesh.Indices.IsEmpty()) {
            Out.Meshes.Add(ImportedMesh::Combine({ mesh }, UniqueName(InNode.mName.C_Str(), "Mesh", MeshNames)));
        }

        for (uint32_t i = 0; i < InNode.mNumChildren; i++) {
            ReadNode(*InNode.mChildren[i], transform);
        }
    }
};

}

bool AssimpCollectionImporter::CanImport(const String& InExtension) const {
    return Assimp::Importer().IsExtensionSupported(InExtension);
}

bool AssimpCollectionImporter::Import(const String& InFilePath, ImportedCollection& OutCollection) {
    OutCollection = ImportedCollection();

    Assimp::Importer importer;
    importer.SetIOHandler(new RecordingIOSystem(OutCollection.SourceFiles));
    importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);
    const aiScene* scene = importer.ReadFile(InFilePath,
        aiProcess_Triangulate | aiProcess_SortByPType | aiProcess_JoinIdenticalVertices | aiProcess_FlipUVs
        | aiProcess_LimitBoneWeights);
    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
        AE_WARN("Assimp could not read '{0}': {1}", InFilePath, importer.GetErrorString());
        return false;
    }

    SceneReader reader{ *scene, fs::path(InFilePath).parent_path(), OutCollection, {}, {}, {}, {} };
    reader.ReadMaterials();
    reader.ReadSkeletons();
    reader.ReadNode(*scene->mRootNode, aiMatrix4x4());
    reader.ReadAnimations();
    return true;
}
