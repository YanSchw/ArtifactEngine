#include "SkeletalMeshEditorTab.h"
#include "DetailsTab.h"
#include "ViewportTab.h"
#include "EditorWindow.h"
#include "PreviewEnvironment.h"
#include "UI/UIDockArea.h"
#include "UI/EditorIcons.h"
#include "UI/EditorStyle.h"
#include "GameFramework/UIBuilder.h"
#include "GameFramework/SkeletalMeshNode.h"
#include "GameFramework/SkeletonNode.h"
#include "GameFramework/World.h"
#include "Assets/AssetManager.h"
#include "Assets/SkeletalMesh.h"

SkeletalMeshEditorTab::SkeletalMeshEditorTab() {
    SetEditedWorld(new World());
    m_Environment = GetEditedWorld()->Spawn<PreviewEnvironment>();

    UIDockArea* area = GetDockArea();
    m_Viewport = area->DockNew<ViewportTab>(UIDockSlot::Center);
    area->DockNew<DetailsTab>(UIDockSlot::Right, nullptr, 0.35f);
}

void SkeletalMeshEditorTab::OpenMesh(SkeletalMesh* InMesh) {
    m_Mesh = InMesh;
    if (InMesh) {
        AssetManager::Get().LoadAsset(InMesh);
    }
    BuildInstance();
    SetSelection(InMesh);
    if (EditorWindow* window = GetOwnerWindow()) {
        window->MarkChromeDirty();
    }
}

void SkeletalMeshEditorTab::BuildInstance() {
    if (Node* previous = m_Instance.Get()) {
        previous->Destroy();
        GetEditedWorld()->ResolvePendingKills();
    }
    m_Instance = nullptr;

    SkeletalMesh* mesh = m_Mesh.Get();
    if (!mesh) {
        return;
    }

    SkeletonNode* skeleton = GetEditedWorld()->Spawn<SkeletonNode>();
    skeleton->SetName(mesh->GetDisplayName());
    skeleton->SetSkeleton(mesh->GetSkeleton());
    if (SkeletalMeshNode* meshNode = Cast<SkeletalMeshNode>(skeleton->AttachChild(SkeletalMeshNode::StaticClass()))) {
        meshNode->SetName("Mesh");
        meshNode->SetMesh(mesh);
    }
    m_Instance = skeleton;
}

void SkeletalMeshEditorTab::Reimport() {
    m_ReimportPending = false;
    if (SkeletalMesh* mesh = m_Mesh.Get()) {
        mesh->Reimport();
        SkeletonNode* skeleton = Cast<SkeletonNode>(m_Instance.Get());
        if (!skeleton || skeleton->GetSkeleton() != mesh->GetSkeleton()) {
            BuildInstance();
        }
    }
}

void SkeletalMeshEditorTab::Save() {
    SkeletalMesh* mesh = m_Mesh.Get();
    if (!mesh) {
        AE_WARN("There is no skeletal mesh open to save");
        return;
    }
    if (AssetManager::Get().SaveAsset(mesh)) {
        BroadcastAssetSaved(mesh, this);
    }
}

void SkeletalMeshEditorTab::OnObjectEdited(Object* InObject) {
    if (InObject == (Object*)m_Mesh.Get()) {
        m_ReimportPending = true;
    }
}

void SkeletalMeshEditorTab::OnUIUpdate(const UIFrameContext& InContext) {
    if (m_ReimportPending) {
        Reimport();
    }
    MajorTab::OnUIUpdate(InContext);
}

Asset* SkeletalMeshEditorTab::GetEditedAsset() const {
    return m_Mesh.Get();
}

Node* SkeletalMeshEditorTab::GetAssetRootNode() const {
    return m_Instance.Get();
}

String SkeletalMeshEditorTab::GetTabTitle() const {
    SkeletalMesh* mesh = m_Mesh.Get();
    return mesh ? mesh->GetDisplayName() : String("Untitled Skeletal Mesh");
}

VectorImage* SkeletalMeshEditorTab::GetTabIcon() const {
    return EditorIcons::SkeletalMesh();
}

void SkeletalMeshEditorTab::BuildToolBar(UINode& InToolBar) {
    EditorStyle::ToolButton(InToolBar, EditorIcons::Save(), "Save", [this] { Save(); });

    UIButton& reimport = UI::Button(InToolBar, "Reimport", [this] { m_ReimportPending = true; });
    reimport.Size = { 90.0_px, 1.0_rel };
    EditorStyle::ApplyButtonStyle(reimport);
}
