#include "MajorTab.h"
#include "MinorTab.h"
#include "MinorTabStandaloneWindow.h"
#include "EditorWindow.h"
#include "EditorTransaction.h"
#include "UI/UIDockArea.h"
#include "UI/EditorIcons.h"
#include "Assets/Mesh.h"
#include "Assets/SkeletalMesh.h"
#include "Assets/Skeleton.h"
#include "GameFramework/SkeletalMeshNode.h"
#include "GameFramework/SkeletonNode.h"
#include "GameFramework/World.h"
#include "Assets/Blueprint.h"
#include "Assets/NodeRecord.h"
#include "GameFramework/StaticMeshNode.h"
#include "GameFramework/ParticleSystemEmitterNode.h"
#include "Assets/ParticleSystemAsset.h"
#include "Assets/Animation.h"
#include "Assets/AnimationGraph.h"
#include "GameFramework/AnimatorNode.h"
#include "Particles/ParticlePreview.h"

static constexpr float s_TransactionTimeout = 0.35f;
static constexpr int32_t s_HistoryDepth = 256;

static void CollectDockedTabs(UIDockNode* InNode, Array<MinorTab*>& OutTabs) {
    if (!InNode) {
        return;
    }
    OutTabs += InNode->GetTabs();
    CollectDockedTabs(InNode->GetChildA(), OutTabs);
    CollectDockedTabs(InNode->GetChildB(), OutTabs);
}

Array<MinorTab*> MajorTab::GetMinorTabs() const {
    Array<MinorTab*> tabs;
    CollectDockedTabs(m_DockArea->GetRoot(), tabs);
    for (const WeakObjectPtr<MinorTabStandaloneWindow>& weak : m_FloatingWindows) {
        MinorTabStandaloneWindow* window = weak.Get();
        if (MinorTab* tab = window ? window->GetTab() : nullptr) {
            tabs.Add(tab);
        }
    }
    return tabs;
}

MinorTab* MajorTab::FindMinorTab(const Class& InClass) const {
    for (MinorTab* tab : GetMinorTabs()) {
        if (tab->IsA(InClass)) {
            return tab;
        }
    }
    return nullptr;
}

void MajorTab::SetEditedWorld(World* InWorld) {
    m_World = InWorld;
    for (MinorTab* tab : GetMinorTabs()) {
        tab->SetEditedWorld(InWorld);
    }
}

MajorTab::MajorTab() {
    Fill();
    m_DockArea = Add<UIDockArea>();
}

VectorImage* MajorTab::GetTabIcon() const {
    return EditorIcons::Document();
}

void MajorTab::BroadcastAssetSaved(Asset* InAsset, MajorTab* InSource) {
    if (!InAsset) {
        return;
    }

    Array<MajorTab*> targets;
    for (const SharedObjectPtr<ThemedWindow>& window : ThemedWindow::GetAllWindows()) {
        EditorWindow* editorWindow = window.Get() ? window->As<EditorWindow>() : nullptr;
        if (!editorWindow) {
            continue;
        }
        for (MajorTab* tab : editorWindow->GetOpenTabs()) {
            if (tab && tab != InSource) {
                targets.Add(tab);
            }
        }
    }

    for (MajorTab* tab : targets) {
        if (World* world = tab->GetAuthoringWorld()) {
            for (Node* node : Array<Node*>(world->GetAllNodes())) {
                SkeletonNode* skeleton = Cast<SkeletonNode>(node);
                if (skeleton && skeleton->IsOutOfDate()) {
                    skeleton->RebuildBones();
                }
            }
        }
        tab->OnAssetSaved(InAsset);
    }
}

bool MajorTab::IsSpawnableAsset(Asset* InAsset) {
    return InAsset && (InAsset->IsA(Mesh::StaticClass()) || InAsset->IsA(Blueprint::StaticClass())
                       || InAsset->IsA(SkeletalMesh::StaticClass()) || InAsset->IsA(Skeleton::StaticClass())
                       || InAsset->IsA(ParticleSystemAsset::StaticClass()) || InAsset->IsA(Animation::StaticClass())
                       || InAsset->IsA(AnimationGraph::StaticClass()));
}

Node* MajorTab::SpawnFromAsset(Asset* InAsset, Node& InParent) {
    if (Mesh* mesh = Cast<Mesh>(InAsset)) {
        StaticMeshNode* node = Cast<StaticMeshNode>(InParent.AttachChild(StaticMeshNode::StaticClass()));
        if (node) {
            node->SetMesh(mesh);
            node->MarkPropertyOverridden("m_Mesh");
            node->SetName(mesh->GetDisplayName());
        }
        return node;
    }
    if (Skeleton* skeleton = Cast<Skeleton>(InAsset)) {
        SkeletonNode* node = Cast<SkeletonNode>(InParent.AttachChild(SkeletonNode::StaticClass()));
        if (node) {
            node->SetName(skeleton->GetDisplayName());
            node->SetSkeleton(skeleton);
            node->MarkPropertyOverridden("m_Skeleton");
        }
        return node;
    }
    if (SkeletalMesh* skeletalMesh = Cast<SkeletalMesh>(InAsset)) {
        SkeletonNode* skeleton = Cast<SkeletonNode>(InParent.AttachChild(SkeletonNode::StaticClass()));
        if (!skeleton) {
            return nullptr;
        }
        skeleton->SetName(skeletalMesh->GetDisplayName());
        if (skeletalMesh->GetSkeleton()) {
            skeleton->SetSkeleton(skeletalMesh->GetSkeleton());
            skeleton->MarkPropertyOverridden("m_Skeleton");
        }
        if (SkeletalMeshNode* node = Cast<SkeletalMeshNode>(skeleton->AttachChild(SkeletalMeshNode::StaticClass()))) {
            node->SetName("Mesh");
            node->SetMesh(skeletalMesh);
            node->MarkPropertyOverridden("m_Mesh");
        }
        return skeleton;
    }
    if (ParticleSystemAsset* system = Cast<ParticleSystemAsset>(InAsset)) {
        ParticleSystemEmitterNode* node = Cast<ParticleSystemEmitterNode>(InParent.AttachChild(ParticleSystemEmitterNode::StaticClass()));
        if (node) {
            node->SetSystem(system);
            node->MarkPropertyOverridden("m_System");
            node->SetName(system->GetDisplayName());
        }
        return node;
    }
    if (Cast<Animation>(InAsset) || Cast<AnimationGraph>(InAsset)) {
        AnimatorNode* node = Cast<AnimatorNode>(InParent.AttachChild(AnimatorNode::StaticClass()));
        if (!node) {
            return nullptr;
        }
        if (Animation* animation = Cast<Animation>(InAsset)) {
            node->SetAnimation(animation);
            node->MarkPropertyOverridden("m_Animation");
        } else {
            node->SetAnimationGraph(Cast<AnimationGraph>(InAsset));
            node->MarkPropertyOverridden("m_Source");
            node->MarkPropertyOverridden("m_AnimationGraph");
        }
        node->SetName("Animator");
        return node;
    }
    if (Blueprint* blueprint = Cast<Blueprint>(InAsset)) {
        Node* node = InParent.AttachChild(Class::FromBlueprint(blueprint->GetId()));
        if (node) {
            node->SetName(blueprint->GetDisplayName());
        }
        return node;
    }
    return nullptr;
}

Array<Node*> MajorTab::DuplicateNodes(const Array<Node*>& InNodes) {
    Array<SharedObjectPtr<NodeRecord>> records;
    for (Node* node : InNodes) {
        records.Add(NodeRecord::CaptureStandalone(*node));
    }
    for (Node* node : InNodes) {
        BeginTransaction("Duplicate", node->GetParent());
    }

    Array<Node*> duplicates;
    for (int32_t i = 0; i < records.Size(); i++) {
        if (Node* duplicate = records[i]->Instantiate(InNodes[i]->GetParent())) {
            duplicates.Add(duplicate);
        }
    }
    return duplicates;
}

void MajorTab::OnBind() {
    Super::OnBind();

    if (World* world = GetAuthoringWorld()) {
        world->ResolvePendingKills();
    }
}

void MajorTab::OnUIUpdate(const UIFrameContext& InContext) {
    Super::OnUIUpdate(InContext);

    if (World* world = GetAuthoringWorld(); world && GetPlayState() == PlayState::Editor) {
        ParticlePreview::Tick(*world, (float)InContext.DeltaTime);
    }

    if (m_OpenTransaction) {
        if (m_TransactionIdle > s_TransactionTimeout && !InContext.CursorDown) {
            EndTransaction();
        }
        m_TransactionIdle += InContext.DeltaTime;
    }
}

MajorTab* MajorTab::FindFor(const UINode& InNode) {
    for (Node* current = const_cast<UINode*>(&InNode); current; current = current->GetParent()) {
        if (MajorTab* major = Cast<MajorTab>(current)) {
            return major;
        }
        if (MinorTab* minor = Cast<MinorTab>(current)) {
            return minor->GetMajorTab();
        }
    }
    return nullptr;
}

void MajorTab::BeginTransaction(const String& InTitle, Object* InObject, std::function<Object*()> InLocator) {
    if (!InObject) {
        return;
    }
    if (m_OpenTransaction && m_OpenTransaction->Title != InTitle) {
        EndTransaction();
    }
    const bool opening = !m_OpenTransaction;
    if (opening) {
        m_OpenTransaction = SharedObjectPtr<EditorTransaction>(new EditorTransaction(InTitle));
    }
    m_OpenTransaction->Record(InObject, InLocator);
    if (opening) {
        OnTransactionOpened(*m_OpenTransaction);
    }
    m_TransactionIdle = 0.0f;
}

void MajorTab::EndTransaction() {
    SharedObjectPtr<EditorTransaction> transaction = m_OpenTransaction;
    m_OpenTransaction = nullptr;
    m_TransactionIdle = 0.0f;
    if (!transaction || transaction->IsUnchanged()) {
        return;
    }
    transaction->Relocate();

    m_UndoStack.Add(transaction);
    if (m_UndoStack.Size() > s_HistoryDepth) {
        m_UndoStack.RemoveFirstItem();
    }
    m_RedoStack.Clear();
}

void MajorTab::CancelTransaction() {
    SharedObjectPtr<EditorTransaction> transaction = m_OpenTransaction;
    m_OpenTransaction = nullptr;
    m_TransactionIdle = 0.0f;
    if (transaction) {
        RestoreTransaction(*transaction);
    }
}

bool MajorTab::RestoreTransaction(EditorTransaction& InTransaction) {
    return InTransaction.Restore(*this);
}

String MajorTab::GetUndoTitle() const {
    if (m_OpenTransaction) {
        return m_OpenTransaction->Title;
    }
    return m_UndoStack.IsEmpty() ? String() : m_UndoStack[m_UndoStack.Last()]->Title;
}

String MajorTab::GetRedoTitle() const {
    return m_RedoStack.IsEmpty() ? String() : m_RedoStack[m_RedoStack.Last()]->Title;
}

void MajorTab::Undo() {
    EndTransaction();
    while (!m_UndoStack.IsEmpty()) {
        SharedObjectPtr<EditorTransaction> transaction = m_UndoStack.LastItem();
        m_UndoStack.RemoveLastItem();
        if (RestoreTransaction(*transaction)) {
            m_RedoStack.Add(transaction);
            return;
        }
    }
}

void MajorTab::Redo() {
    EndTransaction();
    while (!m_RedoStack.IsEmpty()) {
        SharedObjectPtr<EditorTransaction> transaction = m_RedoStack.LastItem();
        m_RedoStack.RemoveLastItem();
        if (RestoreTransaction(*transaction)) {
            m_UndoStack.Add(transaction);
            return;
        }
    }
}

Array<Object*> MajorTab::GetSelection() const {
    Array<Object*> alive;
    for (const WeakObjectPtr<Object>& weak : m_Selection) {
        if (Object* object = weak.Get()) {
            alive.Add(object);
        }
    }
    return alive;
}

int32_t MajorTab::GetSelectionCount() const {
    return GetSelection().Size();
}

Object* MajorTab::GetSoleSelection() const {
    Array<Object*> alive = GetSelection();
    return alive.Size() == 1 ? alive[0] : nullptr;
}

bool MajorTab::IsSelected(Object* InObject) const {
    if (!InObject) {
        return false;
    }
    for (const WeakObjectPtr<Object>& weak : m_Selection) {
        if (weak.Get() == InObject) {
            return true;
        }
    }
    return false;
}

void MajorTab::SetSelection(Object* InObject) {
    m_Selection.Clear();
    AddToSelection(InObject);
}

void MajorTab::SetSelection(const Array<Object*>& InObjects) {
    m_Selection.Clear();
    for (Object* object : InObjects) {
        AddToSelection(object);
    }
}

void MajorTab::AddToSelection(Object* InObject) {
    if (InObject && !IsSelected(InObject)) {
        m_Selection.Add(WeakObjectPtr<Object>(InObject));
    }
}

void MajorTab::RemoveFromSelection(Object* InObject) {
    for (int32_t i = 0; i < m_Selection.Size(); i++) {
        if (m_Selection[i].Get() == InObject) {
            m_Selection.RemoveAt(i);
            return;
        }
    }
}

void MajorTab::ToggleSelection(Object* InObject) {
    if (IsSelected(InObject)) {
        RemoveFromSelection(InObject);
    } else {
        AddToSelection(InObject);
    }
}

void MajorTab::ClearSelection() {
    m_Selection.Clear();
}

MajorTab::~MajorTab() {
    for (WeakObjectPtr<MinorTabStandaloneWindow>& weak : m_FloatingWindows) {
        if (MinorTabStandaloneWindow* window = weak.Get()) {
            ThemedWindow::DestroyWindow(window);
        }
    }
}

void MajorTab::FloatTab(MinorTab* InTab, const Vec2& InScreenPos) {
    SharedObjectPtr<MinorTabStandaloneWindow> window = MinorTabStandaloneWindow::Create(InTab, this, InScreenPos);
    m_FloatingWindows.Add(WeakObjectPtr<MinorTabStandaloneWindow>(window.Get()));
}

void MajorTab::ReDockFloatingTab(MinorTabStandaloneWindow* InWindow) {
    for (int32_t i = 0; i < m_FloatingWindows.Size(); i++) {
        if (m_FloatingWindows[i].Get() == InWindow) {
            m_FloatingWindows.RemoveAt(i);
            break;
        }
    }
    if (MinorTab* tab = InWindow->GetTab()) {
        m_DockArea->Dock(tab, UIDockSlot::Center);
    }
}

void MajorTab::SetFloatingWindowsVisible(bool InVisible) {
    for (WeakObjectPtr<MinorTabStandaloneWindow>& weak : m_FloatingWindows) {
        if (MinorTabStandaloneWindow* window = weak.Get()) {
            if (InVisible) {
                window->Show();
            } else {
                window->Hide();
            }
        }
    }
}
