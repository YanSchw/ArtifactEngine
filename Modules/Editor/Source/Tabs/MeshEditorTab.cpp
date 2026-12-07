#include "MeshEditorTab.h"

#include "AssetPreviewTab.h"
#include "DetailsTab.h"
#include "EditorWindow.h"
#include "Collision/MeshCollisionEditing.h"
#include "Details/DetailsCustomization.h"
#include "UI/UIContextMenu.h"
#include "UI/UIDockArea.h"
#include "UI/EditorIcons.h"
#include "UI/EditorStyle.h"
#include "GameFramework/UIBuilder.h"
#include "Assets/AssetManager.h"
#include "Assets/Material.h"
#include "Assets/Mesh.h"
#include "GameFramework/StaticMeshNode.h"

static const Vec4 s_CollisionColor = HexColor(0xE0566E);
static constexpr float s_CollisionThickness = 1.5f;

MeshEditorTab::MeshEditorTab() {
    UIDockArea* area = GetDockArea();
    m_Preview = area->DockNew<AssetPreviewTab>(UIDockSlot::Center);
    area->DockNew<DetailsTab>(UIDockSlot::Right, nullptr, 0.35f);

    m_Preview->DrawOverlay = [this](World* InWorld, const StaticMeshNode& InNode) {
        if (m_ShowCollision && InNode.GetMesh()) {
            MeshCollisionEditing::Draw(InWorld, InNode.GetMesh()->GetCollision(), InNode, s_CollisionColor, s_CollisionThickness);
        }
    };
}

void MeshEditorTab::OpenMesh(Mesh* InMesh) {
    m_Mesh = InMesh;

    AssetManager::Get().LoadAsset(InMesh);
    m_Preview->SetMesh(InMesh);
    SetSelection(InMesh);

    if (EditorWindow* window = GetOwnerWindow()) {
        window->MarkChromeDirty();
    }
}

void MeshEditorTab::Save() {
    Mesh* mesh = m_Mesh.Get();
    if (!mesh) {
        AE_WARN("There is no mesh open to save");
        return;
    }
    if (AssetManager::Get().SaveAsset(mesh)) {
        BroadcastAssetSaved(mesh, this);
    }
}

void MeshEditorTab::Reimport() {
    m_ReimportPending = false;

    Mesh* mesh = m_Mesh.Get();
    if (!mesh) {
        return;
    }
    mesh->Reimport();
    AssetManager::Get().LoadAsset(mesh->GetMaterial());
}

void MeshEditorTab::EditCollision(const String& InTitle, const std::function<void(Mesh&)>& InEdit) {
    Mesh* mesh = m_Mesh.Get();
    if (!mesh) {
        return;
    }
    BeginTransaction(InTitle, mesh);
    InEdit(*mesh);
    EndTransaction();
    DetailsCustomization::NotifyPropertyEdited(this, mesh, "m_Collision");
}

void MeshEditorTab::BuildCollisionMenu(UIMenuModel& OutMenu) {
    WeakObjectPtr<MeshEditorTab> self = this;
    auto edit = [self](const String& InTitle, std::function<void(Mesh&)> InEdit) {
        return [self, InTitle, InEdit] {
            if (MeshEditorTab* tab = self.Get()) {
                tab->EditCollision(InTitle, InEdit);
            }
        };
    };
    auto addShape = [&edit](const String& InTitle, MeshColliderShape InShape) {
        return edit(InTitle, [InShape](Mesh& OutMesh) { MeshCollisionEditing::AddFittedShape(OutMesh, InShape); });
    };

    const Mesh* mesh = m_Mesh.Get();
    const bool hasCollision = mesh && !mesh->GetCollision().IsEmpty();
    const bool hasHulls = mesh && !mesh->GetCollision().ConvexHulls.IsEmpty();

    OutMenu.Section("Simple Collision");
    OutMenu.Item("Add Box Collision", addShape("Add Box Collision", MeshColliderShape::Box)).Icon(EditorIcons::BoxShape());
    OutMenu.Item("Add Sphere Collision", addShape("Add Sphere Collision", MeshColliderShape::Sphere)).Icon(EditorIcons::SphereShape());
    OutMenu.Item("Add Capsule Collision", addShape("Add Capsule Collision", MeshColliderShape::Capsule)).Icon(EditorIcons::CapsuleShape());
    OutMenu.Item("Add Plane Collision", addShape("Add Plane Collision", MeshColliderShape::Plane)).Icon(EditorIcons::PlaneShape());
    OutMenu.Section("Convex Collision");
    OutMenu.Item("Auto Convex Collision", edit("Auto Convex Collision", [](Mesh& OutMesh) { MeshCollisionEditing::GenerateConvexHulls(OutMesh); }))
        .Tooltip("Decomposes the mesh into convex hulls, using the Convex Decomposition settings in Details");
    OutMenu.Item("Remove Convex Collision", edit("Remove Convex Collision", MeshCollisionEditing::RemoveConvexHulls)).Enabled(hasHulls);
    OutMenu.Separator();
    OutMenu.Item("Remove All Collision", edit("Remove All Collision", MeshCollisionEditing::RemoveAll)).Icon(EditorIcons::Delete()).Enabled(hasCollision);
}

void MeshEditorTab::OnObjectEdited(Object* InObject) {
    Mesh* mesh = m_Mesh.Get();
    if (mesh && InObject == (Object*)mesh && mesh->IsImportStale()) {
        m_ReimportPending = true;
    }
}

void MeshEditorTab::OnUIUpdate(const UIFrameContext& InContext) {
    if (m_ReimportPending) {
        Reimport();
    }
    MajorTab::OnUIUpdate(InContext);
}

Asset* MeshEditorTab::GetEditedAsset() const {
    return m_Mesh.Get();
}

String MeshEditorTab::GetTabTitle() const {
    Mesh* mesh = m_Mesh.Get();
    return mesh ? mesh->GetDisplayName() : String("Untitled Mesh");
}

VectorImage* MeshEditorTab::GetTabIcon() const {
    return EditorIcons::Mesh();
}

void MeshEditorTab::BuildToolBar(UINode& InToolBar) {
    EditorStyle::ToolButton(InToolBar, EditorIcons::Save(), "Save", [this] { Save(); });

    UIButton& reimport = UI::Button(InToolBar, "Reimport", [this] { m_ReimportPending = true; });
    reimport.Size = { 90.0_px, 1.0_rel };
    EditorStyle::ApplyButtonStyle(reimport);

    UIButton& collision = EditorStyle::IconButton(InToolBar, EditorIcons::BoxShape(), EditorStyle::Text, "Collision", 0.0f, nullptr);
    UIButton* collisionPtr = &collision;
    collision.Clicked = [this, collisionPtr] {
        UIMenuModel menu;
        BuildCollisionMenu(menu);
        UIContextMenu::OpenUnder(*collisionPtr, menu);
    };

    UIButton& show = EditorStyle::ToolButton(InToolBar, EditorIcons::Eye(), "Show collision", [this] { m_ShowCollision = !m_ShowCollision; });
    UIButton* showPtr = &show;
    show.Bind = [this, showPtr] { EditorStyle::SetToggled(*showPtr, m_ShowCollision); };
}
