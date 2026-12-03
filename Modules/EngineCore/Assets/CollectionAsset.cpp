#include "CollectionAsset.h"
#include "AssetManager.h"
#include "Material.h"
#include "NodeRecord.h"
#include "ShaderGraph.h"
#include "SkeletalMesh.h"
#include "Skeleton.h"
#include "Texture2D.h"
#include "Core/EngineConfig.h"
#include "GameFramework/SkeletalMeshNode.h"
#include "GameFramework/SkeletonNode.h"
#include "Graph/NodeGraph.h"
#include "Graph/ShaderGraphNodes.h"
#include "Platform/FileIO.h"
#include "Serialization/Assets/CollectionImporter.h"
#include "Serialization/ThirdParty/nlohmann/json.hpp"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>

namespace fs = std::filesystem;

static constexpr const char* s_WhiteTextureId = "d3cebd91-4419-4b23-b643-a5f23642eec1";

static String ToFileName(const String& InName) {
    String name;
    for (char c : fs::path(InName).filename().string()) {
        name += std::isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' ? c : '_';
    }
    return name;
}

/** The imported color as the BaseColor input, times a BaseColorMap input when there is a texture,
 *  wired into the template's BaseColor. */
static void BuildSurfaceGraph(ShaderGraph& OutGraph, const String& InTemplatePath, const Vec4& InBaseColor, Texture2D* InBaseColorMap) {
    OutGraph.Reset(InTemplatePath);
    NodeGraph* graph = OutGraph.GetGraph();

    GraphNode* output = nullptr;
    for (const SharedObjectPtr<GraphNode>& node : graph->Nodes) {
        output = Cast<ShaderGraphOutputNode>(node.Get()) ? node.Get() : output;
    }
    GraphPin* target = output ? output->FindPin("BaseColor", GraphPinDirection::Input) : nullptr;
    if (!target) {
        AE_WARN("The template '{0}' has no BaseColor for '{1}' to import into", InTemplatePath, OutGraph.GetDisplayName());
        return;
    }

    ShaderGraphValueNode* color = graph->CreateNode<ShaderGraphValueNode>(Vec2(-440.0f, 160.0f));
    color->ValueType = ShaderValueType::Color;
    color->Value = InBaseColor;
    color->ExposeAsInput = true;
    color->InputName = "BaseColor";
    color->SyncPins();

    GraphNode* result = color;
    GraphPin* resultPin = color->FindPin("Value", GraphPinDirection::Output);
    if (InBaseColorMap) {
        ShaderGraphValueNode* map = graph->CreateNode<ShaderGraphValueNode>(Vec2(-440.0f, -60.0f));
        map->ValueType = ShaderValueType::Texture2D;
        map->Texture = InBaseColorMap;
        map->ExposeAsInput = true;
        map->InputName = "BaseColorMap";
        map->SyncPins();

        ShaderGraphBinaryNode* multiply = graph->CreateNode<ShaderGraphBinaryNode>(Vec2(-120.0f, 40.0f));
        multiply->Operation = ShaderBinaryOp::Multiply;
        graph->Connect(*map, *map->FindPin("RGBA", GraphPinDirection::Output), *multiply, *multiply->FindPin("A", GraphPinDirection::Input));
        graph->Connect(*color, *resultPin, *multiply, *multiply->FindPin("B", GraphPinDirection::Input));
        result = multiply;
        resultPin = multiply->FindPin("Result", GraphPinDirection::Output);
    }
    graph->Connect(*result, *resultPin, *output, *target);
}

static Mat4 ImportTransform(const CollectionMeshSettings& InSettings) {
    return glm::scale(glm::translate(Mat4(1.0f), InSettings.Offset), InSettings.Scale);
}

static void Decompose(const Mat4& InMatrix, Vec3& OutPosition, Quat& OutRotation, Vec3& OutScale) {
    Vec3 skew;
    Vec4 perspective;
    glm::decompose(InMatrix, OutScale, OutRotation, OutPosition, skew, perspective);
    OutRotation = glm::normalize(OutRotation);
}

static Mat4 Compose(const Vec3& InPosition, const Quat& InRotation, const Vec3& InScale) {
    return glm::translate(Mat4(1.0f), InPosition) * glm::toMat4(InRotation) * glm::scale(Mat4(1.0f), InScale);
}

static Vec3 Blend(const Vec3& InA, const Vec3& InB, float InAlpha) {
    return glm::mix(InA, InB, InAlpha);
}

static Quat Blend(const Quat& InA, const Quat& InB, float InAlpha) {
    const Quat to = glm::dot(InA, InB) < 0.0f ? -InB : InB;
    return glm::normalize(Quat(InA.w + (to.w - InA.w) * InAlpha, InA.x + (to.x - InA.x) * InAlpha,
                               InA.y + (to.y - InA.y) * InAlpha, InA.z + (to.z - InA.z) * InAlpha));
}

static bool NearlyEqual(const Vec3& InA, const Vec3& InB, float InTolerance) {
    return glm::all(glm::lessThanEqual(glm::abs(InA - InB), Vec3(InTolerance)));
}

static bool NearlyEqual(const Quat& InA, const Quat& InB, float InTolerance) {
    return std::abs(glm::dot(InA, InB)) >= 1.0f - InTolerance;
}

template<typename T>
static T SampleKeys(const Array<ImportedAnimationKey<T>>& InKeys, float InTime, const T& InFallback) {
    if (InKeys.IsEmpty()) {
        return InFallback;
    }
    if (InTime <= InKeys[0].Time) {
        return InKeys[0].Value;
    }
    for (int32_t i = 1; i < InKeys.Size(); i++) {
        if (InTime <= InKeys[i].Time) {
            const float span = InKeys[i].Time - InKeys[i - 1].Time;
            return Blend(InKeys[i - 1].Value, InKeys[i].Value, span > 0.0f ? (InTime - InKeys[i - 1].Time) / span : 1.0f);
        }
    }
    return InKeys[InKeys.Last()].Value;
}

static String ToKeyValue(const Vec3& InValue) {
    return nlohmann::json{ { "X", InValue.x }, { "Y", InValue.y }, { "Z", InValue.z } }.dump();
}

static String ToKeyValue(const Quat& InValue) {
    return nlohmann::json{ { "X", InValue.x }, { "Y", InValue.y }, { "Z", InValue.z }, { "W", InValue.w } }.dump();
}

template<typename T>
static void AddTrack(const Array<int32_t>& InPath, const String& InPropertyName, const Array<T>& InSamples, float InTolerance,
                     Array<AnimationKey>& OutKeys) {
    Array<int32_t> kept = { 0 };
    for (int32_t candidate = 1; candidate + 1 < InSamples.Size(); candidate++) {
        const int32_t from = kept.LastItem();
        const int32_t to = candidate + 1;
        bool linear = true;
        for (int32_t i = from + 1; i < to && linear; i++) {
            const T predicted = Blend(InSamples[from], InSamples[to], (float)(i - from) / (float)(to - from));
            linear = NearlyEqual(InSamples[i], predicted, InTolerance);
        }
        if (!linear) {
            kept.Add(candidate);
        }
    }
    if (InSamples.Size() > 1) {
        kept.Add(InSamples.Last());
    }

    for (int32_t frame : kept) {
        AnimationKey key;
        key.Path = InPath;
        key.PropertyName = InPropertyName;
        key.Frame = frame;
        key.Value = ToKeyValue(InSamples[frame]);
        key.Inherited = true;
        OutKeys.Add(key);
    }
}

static void BuildAnimationKeys(const ImportedAnimation& InSource, const Skeleton& InSkeleton, float InFrameRate,
                               const Mat4& InImportTransform, Array<AnimationKey>& OutKeys) {
    const float frameRate = InFrameRate > 0.0f ? InFrameRate : 30.0f;
    const int32_t frameCount = std::max(1, (int32_t)std::ceil(InSource.Duration * frameRate - 1e-3f));

    for (const ImportedAnimationChannel& channel : InSource.Channels) {
        const int32_t bone = InSkeleton.FindBone(channel.Bone);
        if (bone < 0) {
            continue;
        }
        const Mat4 parent = InSkeleton.GetBones()[bone].Parent < 0 ? InImportTransform * channel.ParentTransform : channel.ParentTransform;

        Array<Vec3> positions;
        Array<Quat> rotations;
        Array<Vec3> scales;
        float extent = 1.0f;
        for (int32_t frame = 0; frame <= frameCount; frame++) {
            const float time = (float)frame / frameRate;
            Vec3 position = SampleKeys(channel.Positions, time, Vec3(0.0f));
            Quat rotation = SampleKeys(channel.Rotations, time, Quat(1.0f, 0.0f, 0.0f, 0.0f));
            Vec3 scale = SampleKeys(channel.Scales, time, Vec3(1.0f));
            if (parent != Mat4(1.0f)) {
                Decompose(parent * Compose(position, rotation, scale), position, rotation, scale);
            }
            positions.Add(position);
            rotations.Add(rotation);
            scales.Add(scale);
            extent = std::max(extent, glm::length(position));
        }

        const Array<int32_t> path = InSkeleton.GetBonePath(bone);
        AddTrack(path, "m_LocalPosition", positions, extent * 1e-4f, OutKeys);
        AddTrack(path, "m_LocalRotation", rotations, 1e-6f, OutKeys);
        AddTrack(path, "m_LocalScale", scales, 1e-4f, OutKeys);
    }
}

static SharedObjectPtr<NodeRecord> MakeAnimationPlaceholder(Skeleton& InSkeleton, SkeletalMesh* InPreviewMesh) {
    NodeRecord* root = new NodeRecord();
    root->ClassName = SkeletonNode::StaticClass().Name;
    root->Values["m_Skeleton"] = InSkeleton.GetId().ToString();

    if (InPreviewMesh) {
        NodeRecord* mesh = new NodeRecord();
        mesh->Name = InPreviewMesh->GetDisplayName();
        mesh->ClassName = SkeletalMeshNode::StaticClass().Name;
        mesh->Values["m_Mesh"] = InPreviewMesh->GetId().ToString();
        root->Children.Add(SharedObjectPtr<NodeRecord>(mesh));
    }
    return SharedObjectPtr<NodeRecord>(root);
}

static void Compile(ShaderGraph& InGraph) {
    if (!InGraph.IsLoaded()) {
        AssetManager::Get().LoadAsset(&InGraph);
        return;
    }
    String error;
    if (!InGraph.Recompile(error)) {
        AE_ERROR("ShaderGraph '{0}' failed to compile:\n{1}", InGraph.GetDisplayName(), error);
    }
}

template<typename T>
T* CollectionAsset::FindOrAddSubAsset(const String& InKey, const String& InName, bool* OutCreated) {
    const UUID id = UUID::Derive(GetId(), InKey);
    Asset* existing = AssetManager::Get().GetAsset(id);
    // Changing how materials are created swaps the class but keeps the id, so references survive.
    if (existing && existing->GetClass() != T::StaticClass()) {
        AssetManager::Get().DeleteAsset(existing);
        existing = nullptr;
    }
    if (OutCreated) {
        *OutCreated = existing == nullptr;
    }
    return existing ? Cast<T>(existing) : Cast<T>(AssetManager::Get().AddSubAsset(Object::Create<T>(), this, id, InName));
}

const ImportedCollection* CollectionAsset::GetImported() {
    if (m_Imported) {
        return m_Imported.get();
    }

    const String path = EngineConfig::ResolveContentPath(m_SourcePath);
    CollectionImporter* importer = AssetImporter::Find<CollectionImporter>(path);
    auto imported = std::make_shared<ImportedCollection>();
    if (!importer || !importer->Import(path, *imported)) {
        AE_WARN("Importing collection from file {0} was unsuccessful!", path);
        return nullptr;
    }
    m_Imported = imported;
    return m_Imported.get();
}

void CollectionAsset::ReleaseImportedOnceSubAssetsLoaded() {
    int32_t unloaded = 0;
    for (Asset* subAsset : AssetManager::Get().GetSubAssets(this)) {
        const bool importsOnLoad = Cast<Mesh>(subAsset) || Cast<SkeletalMesh>(subAsset) || Cast<Animation>(subAsset);
        unloaded += importsOnLoad && !subAsset->IsLoaded() ? 1 : 0;
    }
    // The sub-asset asking right now is still unloaded, and the last one to ask.
    if (unloaded <= 1) {
        m_Imported = nullptr;
    }
}

bool CollectionAsset::ImportMesh(const String& InName, ImportedMesh& OutMesh) {
    const ImportedCollection* imported = GetImported();
    if (!imported) {
        return false;
    }

    bool found = InName.empty();
    if (found) {
        OutMesh = ImportedMesh::Combine(imported->Meshes, GetDisplayName());
    }
    for (const ImportedMesh& mesh : imported->Meshes) {
        if (!found && mesh.Name == InName) {
            OutMesh = mesh;
            found = true;
        }
    }

    if (!m_Reimporting) {
        ReleaseImportedOnceSubAssetsLoaded();
    }
    return found;
}

bool CollectionAsset::ImportAnimationKeys(const String& InName, const Skeleton& InSkeleton, float InFrameRate, Array<AnimationKey>& OutKeys) {
    const ImportedCollection* imported = GetImported();
    if (!imported) {
        return false;
    }

    bool found = false;
    for (const ImportedAnimation& animation : imported->Animations) {
        if (!found && animation.Name == InName) {
            BuildAnimationKeys(animation, InSkeleton, InFrameRate, ImportTransform(m_ImportSettings.Meshes), OutKeys);
            found = true;
        }
    }

    if (!m_Reimporting) {
        ReleaseImportedOnceSubAssetsLoaded();
    }
    return found;
}

String CollectionAsset::ResolveTexture(const ImportedTexture& InTexture) const {
    if (!InTexture.FilePath.empty()) {
        const String contentPath = EngineConfig::ToContentPath(InTexture.FilePath);
        if (contentPath.empty()) {
            AE_WARN("Texture '{0}' of '{1}' is outside every content folder", InTexture.FilePath, m_SourcePath);
        }
        return contentPath;
    }

    // Embedded textures are written out next to the source, so a Texture2D can import them.
    const fs::path source = EngineConfig::ResolveContentPath(m_SourcePath);
    const fs::path file = source.parent_path() / (source.stem().string() + "_" + ToFileName(InTexture.Name) + InTexture.EmbeddedExtension);
    if (!FileIO::WriteBytesToFile(file.string(), InTexture.EmbeddedData.Data(), InTexture.EmbeddedData.Size())) {
        AE_WARN("Failed to write the embedded texture '{0}' to {1}", InTexture.Name, file.string());
        return String();
    }
    return EngineConfig::ToContentPath(file.string());
}

bool CollectionAsset::Reimport() {
    m_Imported = nullptr;
    const ImportedCollection* imported = GetImported();
    if (!imported) {
        return false;
    }
    m_Reimporting = true;

    const CollectionImportSettings& settings = m_ImportSettings;
    Array<Asset*> current;

    const auto importTexture = [&](int32_t InIndex) -> Texture2D* {
        if (InIndex < 0 || !settings.Textures.Import) {
            return nullptr;
        }
        const ImportedTexture& source = imported->Textures[InIndex];
        const String path = ResolveTexture(source);
        if (path.empty()) {
            return nullptr;
        }
        Texture2D* texture = FindOrAddSubAsset<Texture2D>("Texture2D:" + source.Name, source.Name);
        texture->SetSourcePath(path);
        texture->SetGenerateMips(settings.Textures.GenerateMips);
        texture->Reimport();
        if (!current.Contains(texture)) {
            current.Add(texture);
        }
        return texture;
    };

    const Array<ImportedMesh> sourceMeshes = settings.Meshes.Combine
        ? Array<ImportedMesh>({ ImportedMesh::Combine(imported->Meshes, String()) })
        : imported->Meshes;

    // Formats like OBJ always declare a default material, so only the ones geometry uses come in.
    Array<String> usedMaterials;
    for (const ImportedMesh& source : sourceMeshes) {
        for (const SubMesh& subMesh : source.SubMeshes) {
            if (!usedMaterials.Contains(subMesh.Name)) {
                usedMaterials.Add(subMesh.Name);
            }
        }
    }

    // Generated graphs are the user's once they exist: a new template is applied, nothing is rebuilt.
    const CollectionMaterialSettings& materialSettings = settings.Materials;
    const auto useTemplate = [&](ShaderGraph& InGraph) {
        if (InGraph.GetTemplatePath() != materialSettings.ShaderTemplate) {
            InGraph.SetTemplatePath(materialSettings.ShaderTemplate);
        }
        if (settings.Meshes.Skeletal && InGraph.GetSupportedFlags().Contains(ShaderGraphFlag::SkeletalSurface)) {
            InGraph.SetFlagEnabled(ShaderGraphFlag::SkeletalSurface, true);
        }
        Compile(InGraph);
    };

    const Mat4 importTransform = ImportTransform(settings.Meshes);
    Map<String, Skeleton*> skeletons;
    for (const ImportedSkeleton& source : imported->Skeletons) {
        Array<SkeletonBone> bones;
        for (const ImportedBone& importedBone : source.Bones) {
            SkeletonBone bone;
            bone.Name = importedBone.Name;
            bone.Parent = importedBone.Parent;
            bone.Position = importedBone.Position;
            bone.Rotation = importedBone.Rotation;
            bone.Scale = importedBone.Scale;
            if (bone.Parent < 0) {
                Decompose(importTransform * Compose(bone.Position, bone.Rotation, bone.Scale), bone.Position, bone.Rotation, bone.Scale);
            }
            bones.Add(bone);
        }
        Skeleton* skeleton = FindOrAddSubAsset<Skeleton>("Skeleton:" + source.Name, source.Name);
        skeleton->SetImportedBones(bones);
        skeletons[source.Name] = skeleton;
        current.Add(skeleton);
    }

    ShaderGraph* baseGraph = nullptr;
    if (materialSettings.CreateAs == CollectionMaterialMode::Materials) {
        baseGraph = materialSettings.BaseShaderGraph.Get();
        if (!baseGraph) {
            bool created = false;
            baseGraph = FindOrAddSubAsset<ShaderGraph>("ShaderGraph:Base", "Base", &created);
            if (created) {
                BuildSurfaceGraph(*baseGraph, materialSettings.ShaderTemplate, Vec4(1.0f),
                                  AssetManager::Get().GetAsset<Texture2D>(UUID::FromString(s_WhiteTextureId)));
            }
            useTemplate(*baseGraph);
            current.Add(baseGraph);
        }
    }

    Map<String, Material*> materials;
    for (const ImportedMaterial& source : imported->Materials) {
        if (materialSettings.CreateAs == CollectionMaterialMode::None || !usedMaterials.Contains(source.Name)) {
            continue;
        }
        Texture2D* baseColorMap = importTexture(source.BaseColorTexture);
        bool created = false;
        Material* material = nullptr;
        if (materialSettings.CreateAs == CollectionMaterialMode::ShaderGraphs) {
            ShaderGraph* graph = FindOrAddSubAsset<ShaderGraph>("Material:" + source.Name, source.Name, &created);
            if (created) {
                BuildSurfaceGraph(*graph, materialSettings.ShaderTemplate, source.BaseColor, baseColorMap);
            }
            useTemplate(*graph);
            material = graph;
        } else {
            material = FindOrAddSubAsset<Material>("Material:" + source.Name, source.Name, &created);
            if (created || material->GetBaseGraph() != baseGraph) {
                material->SetBaseGraph(baseGraph);
                material->SetInputValue("BaseColor", source.BaseColor);
                if (baseColorMap) {
                    material->SetInputTexture("BaseColorMap", baseColorMap);
                }
            }
        }
        materials[source.Name] = material;
        current.Add(material);
    }

    Map<String, SkeletalMesh*> previewMeshes;
    for (const ImportedMesh& source : sourceMeshes) {
        const String name = source.Name.empty() ? GetDisplayName() : source.Name;
        if (settings.Meshes.Skeletal && source.IsSkinned()) {
            SkeletalMesh* mesh = FindOrAddSubAsset<SkeletalMesh>("Mesh:" + source.Name, name);
            mesh->SetSourceMesh(source.Name);
            mesh->SetNormalMode(settings.Meshes.Normals);
            mesh->SetSkeleton(skeletons.ContainsKey(source.Skeleton) ? skeletons[source.Skeleton] : nullptr);
            for (int32_t slot = 0; slot < source.SubMeshes.Size(); slot++) {
                const String& slotName = source.SubMeshes[slot].Name;
                if (!mesh->GetAssignedMaterial(slot) && materials.ContainsKey(slotName)) {
                    mesh->SetMaterial(slot, materials[slotName]);
                }
            }
            if (mesh->IsLoaded()) {
                mesh->Reimport();
            } else {
                AssetManager::Get().LoadAsset(mesh);
            }
            if (!previewMeshes.ContainsKey(source.Skeleton)) {
                previewMeshes[source.Skeleton] = mesh;
            }
            current.Add(mesh);
            continue;
        }

        Mesh* mesh = FindOrAddSubAsset<Mesh>("Mesh:" + source.Name, name);
        mesh->SetSourceMesh(source.Name);
        mesh->SetImportSettings(settings.Meshes.Scale, settings.Meshes.Offset, settings.Meshes.Normals);
        for (int32_t slot = 0; slot < source.SubMeshes.Size(); slot++) {
            const String& slotName = source.SubMeshes[slot].Name;
            if (!mesh->GetAssignedMaterial(slot) && materials.ContainsKey(slotName)) {
                mesh->SetMaterial(slot, materials[slotName]);
            }
        }
        if (mesh->IsLoaded()) {
            mesh->Reimport();
        } else {
            AssetManager::Get().LoadAsset(mesh);
        }
        current.Add(mesh);
    }

    const CollectionAnimationSettings& animationSettings = settings.Animations;
    for (const ImportedAnimation& source : imported->Animations) {
        Skeleton* skeleton = skeletons.ContainsKey(source.Skeleton) ? skeletons[source.Skeleton] : nullptr;
        if (!animationSettings.Import || !skeleton) {
            continue;
        }
        bool created = false;
        Animation* animation = FindOrAddSubAsset<Animation>("Animation:" + source.Name, source.Name, &created);
        animation->SetSourceAnimation(source.Name);
        animation->SetSkeleton(skeleton);
        animation->SetFrameRate(animationSettings.FrameRate);
        animation->SetFrameCount(std::max(1, (int32_t)std::ceil(source.Duration * animationSettings.FrameRate - 1e-3f)));
        animation->SetConsumeRootMotion(animationSettings.ConsumeRootMotion);
        if (created || animation->GetRootClass() != SkeletonNode::StaticClass()) {
            animation->SetRoot(MakeAnimationPlaceholder(*skeleton, previewMeshes.ContainsKey(source.Skeleton) ? previewMeshes[source.Skeleton] : nullptr));
            animation->SetRootPath({});
        }
        if (animation->IsLoaded()) {
            animation->ReimportInheritedKeys();
        } else {
            AssetManager::Get().LoadAsset(animation);
        }
        current.Add(animation);
    }

    for (Asset* subAsset : AssetManager::Get().GetSubAssets(this)) {
        if (!current.Contains(subAsset)) {
            AssetManager::Get().DeleteAsset(subAsset);
        }
    }

    m_Reimporting = false;
    m_Imported = nullptr;
    return true;
}
