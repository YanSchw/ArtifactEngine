#include "SkeletonEditorTab.h"
#include "DetailsTab.h"
#include "OutlinerTab.h"
#include "ViewportTab.h"
#include "EditorWindow.h"
#include "PreviewEnvironment.h"
#include "UI/UIDockArea.h"
#include "UI/EditorIcons.h"
#include "UI/EditorStyle.h"
#include "GameFramework/UIBuilder.h"
#include "GameFramework/SkeletalMeshNode.h"
#include "GameFramework/SkeletonBoneNode.h"
#include "GameFramework/SkeletonNode.h"
#include "GameFramework/World.h"
#include "Assets/AssetManager.h"
#include "Assets/SkeletalMesh.h"
#include "Assets/Skeleton.h"

SkeletonEditorTab::SkeletonEditorTab() {
    SetEditedWorld(new World());
    m_Environment = GetEditedWorld()->Spawn<PreviewEnvironment>();

    UIDockArea* area = GetDockArea();
    m_Viewport = area->DockNew<ViewportTab>(UIDockSlot::Center);
    OutlinerTab* outliner = area->DockNew<OutlinerTab>(UIDockSlot::Right, nullptr, 0.3f);
    area->DockNew<DetailsTab>(UIDockSlot::Bottom, outliner->GetDockNode(), 0.5f);
}

void SkeletonEditorTab::OpenSkeleton(Skeleton* InSkeleton) {
    m_Skeleton = InSkeleton;
    if (InSkeleton) {
        AssetManager::Get().LoadAsset(InSkeleton);
    }
    BuildInstance();
    if (EditorWindow* window = GetOwnerWindow()) {
        window->MarkChromeDirty();
    }
}

SkeletalMesh* SkeletonEditorTab::FindPreviewMesh() const {
    Skeleton* skeleton = m_Skeleton.Get();
    if (!skeleton) {
        return nullptr;
    }
    for (Asset* asset : AssetManager::Get().GetAssetsOfClass(SkeletalMesh::StaticClass())) {
        SkeletalMesh* mesh = Cast<SkeletalMesh>(asset);
        if (mesh && mesh->GetSkeleton() == skeleton) {
            return mesh;
        }
    }
    return nullptr;
}

void SkeletonEditorTab::BuildInstance() {
    ClearSelection();
    if (SkeletonNode* previous = m_Instance.Get()) {
        previous->Destroy();
        GetEditedWorld()->ResolvePendingKills();
    }
    m_Instance = nullptr;

    Skeleton* skeleton = m_Skeleton.Get();
    if (!skeleton) {
        return;
    }

    SkeletonNode* instance = GetEditedWorld()->Spawn<SkeletonNode>();
    instance->SetName(skeleton->GetDisplayName());
    instance->SetSkeleton(skeleton);
    if (SkeletalMesh* mesh = FindPreviewMesh()) {
        if (SkeletalMeshNode* meshNode = Cast<SkeletalMeshNode>(instance->AttachChild(SkeletalMeshNode::StaticClass()))) {
            meshNode->SetName(mesh->GetDisplayName());
            meshNode->SetMesh(mesh);
        }
    }
    m_Instance = instance;
    SetSelection(instance);
}

void SkeletonEditorTab::ApplyBoneEdits() {
    Skeleton* skeleton = m_Skeleton.Get();
    SkeletonNode* instance = m_Instance.Get();
    if (!skeleton || !instance) {
        return;
    }
    for (int32_t i = 0; i < instance->GetBoneCount() && i < skeleton->GetBoneCount(); i++) {
        SkeletonBoneNode* bone = instance->GetBone(i);
        if (!bone || skeleton->IsBoneImported(i)) {
            continue;
        }
        if (bone->GetName() != skeleton->GetBoneName(i)) {
            skeleton->SetBoneName(i, bone->GetName());
        }
        skeleton->SetBoneRestPose(i, bone->GetLocalPosition(), bone->GetLocalRotation(), bone->GetLocalScale());
    }
}

SkeletonBoneNode* SkeletonEditorTab::GetSelectedBone() const {
    SkeletonBoneNode* bone = Cast<SkeletonBoneNode>(GetSoleSelection());
    return bone && bone->GetSkeletonNode() == m_Instance.Get() ? bone : nullptr;
}

void SkeletonEditorTab::AddBone() {
    Skeleton* skeleton = m_Skeleton.Get();
    SkeletonNode* instance = m_Instance.Get();
    if (!skeleton || !instance) {
        return;
    }
    ApplyBoneEdits();

    SkeletonBoneNode* selected = GetSelectedBone();
    const int32_t parent = selected ? selected->GetBoneIndex() : -1;
    const int32_t bone = skeleton->AddBone("Bone", parent);
    const SkeletonBone* parentBone = skeleton->GetBone(parent);
    const Vec3 offset = parentBone && glm::length(parentBone->Position) > 0.0f ? parentBone->Position : Vec3(0.0f, 0.25f, 0.0f);
    skeleton->SetBoneRestPose(bone, offset, Quat(1.0f, 0.0f, 0.0f, 0.0f), Vec3(1.0f));

    instance->RebuildBones();
    SetSelection(instance->GetBone(bone));
}

void SkeletonEditorTab::RemoveSelectedBone() {
    Skeleton* skeleton = m_Skeleton.Get();
    SkeletonNode* instance = m_Instance.Get();
    SkeletonBoneNode* selected = GetSelectedBone();
    if (!skeleton || !instance || !selected) {
        return;
    }
    ApplyBoneEdits();

    const int32_t parent = skeleton->GetBone(selected->GetBoneIndex())->Parent;
    const String parentName = skeleton->GetBoneName(parent);
    if (!skeleton->RemoveBone(selected->GetBoneIndex())) {
        return;
    }
    ClearSelection();
    instance->RebuildBones();
    GetEditedWorld()->ResolvePendingKills();
    SkeletonBoneNode* parentNode = instance->FindBone(parentName);
    SetSelection(parentNode ? (Object*)parentNode : (Object*)instance);
}

void SkeletonEditorTab::Save() {
    Skeleton* skeleton = m_Skeleton.Get();
    if (!skeleton) {
        AE_WARN("There is no skeleton open to save");
        return;
    }
    ApplyBoneEdits();
    if (SkeletonNode* instance = m_Instance.Get()) {
        instance->RebuildBones();
    }
    if (AssetManager::Get().SaveAsset(skeleton)) {
        BroadcastAssetSaved(skeleton, this);
    }
}

void SkeletonEditorTab::OnPropertyEdited(Object* InObject, const String& InPropertyName) {
    (void)InPropertyName;
    SkeletonBoneNode* bone = Cast<SkeletonBoneNode>(InObject);
    Skeleton* skeleton = m_Skeleton.Get();
    if (!bone || !skeleton || bone->GetSkeletonNode() != m_Instance.Get() || !skeleton->IsBoneImported(bone->GetBoneIndex())) {
        return;
    }
    const SkeletonBone* rest = skeleton->GetBone(bone->GetBoneIndex());
    bone->SetLocalPosition(rest->Position);
    bone->SetLocalRotation(rest->Rotation);
    bone->SetLocalScale(rest->Scale);
}

void SkeletonEditorTab::OnAssetSaved(Asset* InAsset) {
    if (InAsset && InAsset == (Asset*)m_Skeleton.Get()) {
        BuildInstance();
    }
}

Asset* SkeletonEditorTab::GetEditedAsset() const {
    return m_Skeleton.Get();
}

Node* SkeletonEditorTab::GetAssetRootNode() const {
    return m_Instance.Get();
}

String SkeletonEditorTab::GetTabTitle() const {
    Skeleton* skeleton = m_Skeleton.Get();
    return skeleton ? skeleton->GetDisplayName() : String("Untitled Skeleton");
}

VectorImage* SkeletonEditorTab::GetTabIcon() const {
    return EditorIcons::Skeleton();
}

void SkeletonEditorTab::BuildToolBar(UINode& InToolBar) {
    EditorStyle::ToolButton(InToolBar, EditorIcons::Save(), "Save", [this] { Save(); });
    EditorStyle::IconButton(InToolBar, EditorIcons::Add(), EditorStyle::Text, "Add Bone", 96.0f, [this] { AddBone(); });

    EditorStyle::IconButton(InToolBar, EditorIcons::Delete(), EditorStyle::Text, "Remove Bone", 110.0f, [this] { RemoveSelectedBone(); });
}
