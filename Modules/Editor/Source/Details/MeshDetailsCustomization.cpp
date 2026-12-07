#include "MeshDetailsCustomization.h"

#include "DetailsCategory.h"
#include "DetailsRow.h"
#include "Tabs/DetailsTab.h"
#include "Collision/MeshCollisionEditing.h"
#include "UI/EditorIcons.h"
#include "UI/EditorStyle.h"
#include "UI/UIAssetSlot.h"
#include "Assets/Material.h"
#include "GameFramework/UIButton.h"
#include "GameFramework/UILabel.h"
#include "GameFramework/UISvg.h"
#include "UI/UITooltip.h"

String MeshDetailsCustomization::GetSlotLabel(const Mesh& InMesh, int32_t InSlot) {
    return GetSlotLabel(InMesh.GetSubMeshes(), InSlot);
}

String MeshDetailsCustomization::GetSlotLabel(const Array<SubMesh>& InSubMeshes, int32_t InSlot) {
    const String& name = InSubMeshes[InSlot].Name;
    return name.empty() ? "Slot " + std::to_string(InSlot) : name;
}

DetailsRow& MeshDetailsCustomization::AddMaterialSlotRow(UINode& InBody, DetailsTab& InTab, const String& InLabel,
                                                         std::function<Asset*()> InGet, std::function<void(Asset*)> InSet) {
    DetailsRow& row = AddRow(InBody, InTab, InLabel, 0);
    row.Height = 52.0f;

    UIAssetSlot* slot = row.GetValueHost()->Add<UIAssetSlot>();
    slot->Fill();
    slot->AssetClass = Material::StaticClass();
    slot->Thumbnails = &InTab.GetThumbnails();
    slot->GetAsset = std::move(InGet);
    slot->SetAsset = std::move(InSet);
    slot->Build();
    return row;
}

void MeshDetailsCustomization::BuildContent(UINode& InList, Object* InObject, DetailsTab& InTab) {
    Mesh* mesh = Cast<Mesh>(InObject);
    if (!mesh) {
        return;
    }
    if (!mesh->IsSubAsset()) {
        AssetDetailsCustomization::BuildContent(InList, InObject, InTab);
    }
    BuildMaterialSlots(InList, *mesh, InTab);
    BuildCollision(InList, *mesh, InTab);
    BuildConvexDecomposition(InList, *mesh, InTab);
}

void MeshDetailsCustomization::BuildMaterialSlots(UINode& InList, Mesh& InMesh, DetailsTab& InTab) {
    if (InMesh.GetSubMeshes().IsEmpty()) {
        return;
    }

    const WeakObjectPtr<Mesh> weak(&InMesh);
    DetailsCategory& slots = AddCategory(InList, InTab, "Material Slots", 0);
    for (int32_t slot = 0; slot < InMesh.GetSubMeshes().Size(); slot++) {
        AddMaterialSlotRow(*slots.GetBody(), InTab, GetSlotLabel(InMesh, slot),
            [weak, slot]() -> Asset* {
                Mesh* current = weak.Get();
                return current ? current->GetAssignedMaterial(slot) : nullptr;
            },
            [weak, slot, tab = &InTab](Asset* InAsset) {
                if (Mesh* current = weak.Get()) {
                    tab->RecordEdit("Edit Material Slot", current);
                    current->SetMaterial(slot, Cast<Material>(InAsset));
                    NotifyPropertyEdited(tab, current, "m_Materials");
                }
            });
    }
}

void MeshDetailsCustomization::EditCollision(DetailsTab& InTab, const WeakObjectPtr<Mesh>& InMesh, const String& InTitle, void (*InEdit)(Mesh&)) {
    Mesh* mesh = InMesh.Get();
    if (!mesh) {
        return;
    }
    InTab.RecordEdit(InTitle, mesh);
    InEdit(*mesh);
    NotifyPropertyEdited(&InTab, mesh, "m_Collision");
    InTab.MarkDirty();
}

static String DescribeHulls(const Array<ConvexCollider>& InHulls) {
    int32_t vertices = 0;
    for (const ConvexCollider& hull : InHulls) {
        vertices += hull.Vertices.Size();
    }
    return std::to_string(InHulls.Size()) + (InHulls.Size() == 1 ? " hull, " : " hulls, ")
         + std::to_string(vertices) + (vertices == 1 ? " vertex" : " vertices");
}

void MeshDetailsCustomization::BuildCollision(UINode& InList, Mesh& InMesh, DetailsTab& InTab) {
    Property* collision = Property::FindTypeProperty(Mesh::StaticClass(), "m_Collision");
    const WeakObjectPtr<Mesh> weak(&InMesh);
    DetailsCategory& category = AddCategory(InList, InTab, "Collision", 0);

    for (Property* member : GetInnerProperties(collision)) {
        if (member->Name != "ConvexHulls") {
            AddPropertyRow(*category.GetBody(), InTab, weak, collision->Offset, member, 0, collision, String(), collision->Name);
            continue;
        }

        DetailsRow& row = AddRow(*category.GetBody(), InTab, "Convex Hulls", 0);
        UILabel* summary = row.GetValueHost()->Add<UILabel>();
        summary->Fill();
        summary->Position = Vec2(6.0f, 0.0f);
        summary->FontSize = EditorStyle::FontSize;
        summary->Color = EditorStyle::TextDim;
        summary->VAlign = UIVAlign::Middle;
        summary->Bind = [summary, weak] {
            const Mesh* mesh = weak.Get();
            summary->Text = mesh ? DescribeHulls(mesh->GetCollision().ConvexHulls) : String();
        };

        UIButton* remove = row.AddTrailingHost(22.0f)->Add<UIButton>();
        remove->Anchor = remove->Pivot = Vec2(0.5f);
        remove->Size = Vec2(20.0f, 20.0f);
        remove->NormalColor = Vec4(0.0f);
        remove->HoverColor = EditorStyle::TabHover;
        remove->PressedColor = EditorStyle::ButtonPressed;
        remove->Add<UITooltip>()->Text = "Remove convex collision";
        UISvg* icon = remove->Add<UISvg>();
        icon->Center(Vec2(13.0f, 13.0f));
        icon->Image = EditorIcons::Delete();
        icon->Tint = EditorStyle::TextDim;
        remove->Clicked = [weak, tab = &InTab] {
            EditCollision(*tab, weak, "Remove Convex Collision", MeshCollisionEditing::RemoveConvexHulls);
        };
    }
}

void MeshDetailsCustomization::BuildConvexDecomposition(UINode& InList, Mesh& InMesh, DetailsTab& InTab) {
    Property* settings = Property::FindTypeProperty(Mesh::StaticClass(), "m_ConvexDecomposition");
    const WeakObjectPtr<Mesh> weak(&InMesh);
    DetailsCategory& category = AddCategory(InList, InTab, "Convex Decomposition", 0);

    for (Property* member : GetInnerProperties(settings)) {
        AddPropertyRow(*category.GetBody(), InTab, weak, settings->Offset, member, 0, settings, String(), settings->Name);
    }

    DetailsRow& row = AddRow(*category.GetBody(), InTab, "", 0);
    UIButton* generate = row.GetValueHost()->Add<UIButton>();
    generate->Fill();
    generate->SetCaption("Generate Convex Collision");
    EditorStyle::ApplyButtonStyle(*generate);
    generate->Clicked = [weak, tab = &InTab] {
        EditCollision(*tab, weak, "Generate Convex Collision", [](Mesh& OutMesh) { MeshCollisionEditing::GenerateConvexHulls(OutMesh); });
    };
}

void MeshDetailsCustomization::BuildClassCategory(DetailsCategory& InCategory, const Class& InClass, Object* InObject, DetailsTab& InTab) {
    WeakObjectPtr<Object> weak(InObject);
    for (Property* property : Property::GetTypeProperties(InClass.Name)) {
        if (property->Name != "m_Materials" && property->Name != "m_SourceMesh"
            && property->Name != "m_Collision" && property->Name != "m_ConvexDecomposition") {
            AddPropertyRow(*InCategory.GetBody(), InTab, weak, 0, property, 0);
        }
    }
}
