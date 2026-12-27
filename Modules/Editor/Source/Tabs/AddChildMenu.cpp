#include "AddChildMenu.h"
#include "MajorTab.h"
#include "OutlinerTab.h"
#include "Assets/AssetManager.h"
#include "Assets/Blueprint.h"
#include "GameFramework/Node.h"
#include "Settings/EditorCache.h"
#include "UI/EditorIcons.h"
#include "UI/UIMenuModel.h"

struct BasicShape {
    UUID MeshId;
    VectorImage* (*GetIcon)();
};

static const Array<BasicShape>& GetBasicShapes() {
    static const Array<BasicShape> s_Shapes = {
        { UUID::FromString("c6308770-3a5b-4b2b-9cec-14ba803ff817"), &EditorIcons::BoxShape },
        { UUID::FromString("f70b2731-f584-44ec-9ccb-d6c9eb7f01b6"), &EditorIcons::SphereShape },
        { UUID::FromString("06fac0ef-a0f4-47d9-a53c-848996022a8a"), &EditorIcons::CapsuleShape },
        { UUID::FromString("5c648b32-db26-40ec-8cc9-a5773afe56ac"), &EditorIcons::CylinderShape },
        { UUID::FromString("8c3bd9ca-7ca8-4472-9765-5e3df4939b4b"), &EditorIcons::PlaneShape },
    };
    return s_Shapes;
}

static VectorImage* GetSpawnIcon(const Asset& InAsset) {
    for (const BasicShape& shape : GetBasicShapes()) {
        if (shape.MeshId == InAsset.GetId()) {
            return shape.GetIcon();
        }
    }
    return EditorIcons::GetAssetIcon(InAsset.GetClass());
}

static UUID GetEditedBlueprintId(const WeakObjectPtr<OutlinerTab>& InOwner) {
    MajorTab* document = InOwner.Get() ? InOwner.Get()->GetMajorTab() : nullptr;
    Blueprint* edited = document ? Cast<Blueprint>(document->GetEditedAsset()) : nullptr;
    return edited ? edited->GetId() : UUID::INVALID;
}

static Node* SpawnChild(Node& InParent, const EditorRecentNode& InSource) {
    if (InSource.AssetId.IsValid()) {
        return MajorTab::SpawnFromAsset(AssetManager::Get().GetAsset(InSource.AssetId), InParent);
    }
    Node* child = InParent.AttachChild(InSource.NodeClass);
    if (child) {
        child->SetName(InSource.NodeClass);
    }
    return child;
}

static void AddChildFromMenu(const WeakObjectPtr<OutlinerTab>& InOwner, const WeakObjectPtr<Node>& InParent, const EditorRecentNode& InSource) {
    OutlinerTab* owner = InOwner.Get();
    Node* parent = InParent.Get();
    if (!owner || !parent) {
        return;
    }
    owner->RecordEdit("Add Child", parent);
    Node* child = SpawnChild(*parent, InSource);
    if (!child) {
        return;
    }
    EditorCache::Get().AddRecentNode(InSource);
    if (!owner->IsExpanded(parent)) {
        owner->ToggleExpanded(parent);
    }
    owner->HandleRowClick(child, false, false);
}

static void AddClassItem(UIMenuModel& OutMenu, const WeakObjectPtr<OutlinerTab>& InOwner, const WeakObjectPtr<Node>& InParent,
                         const Class& InClass) {
    if (!InClass.IsDefaultConstructable()) {
        return;
    }
    OutMenu.Item(InClass.Name, [InOwner, InParent, InClass] {
        AddChildFromMenu(InOwner, InParent, { InClass.Name, UUID::INVALID });
    }).Icon(EditorIcons::GetNodeIcon(InClass));
}

static void AddAssetItem(UIMenuModel& OutMenu, const WeakObjectPtr<OutlinerTab>& InOwner, const WeakObjectPtr<Node>& InParent,
                         const UUID& InAssetId) {
    Asset* asset = AssetManager::Get().GetAsset(InAssetId);
    if (!asset) {
        return;
    }
    const String name = asset->GetDisplayName();
    const bool recursive = asset->IsA<Blueprint>() && Blueprint::WouldRecurse(GetEditedBlueprintId(InOwner), InAssetId);

    OutMenu.Item(name, [InOwner, InParent, InAssetId] {
        AddChildFromMenu(InOwner, InParent, { String(), InAssetId });
    }).Icon(GetSpawnIcon(*asset))
      .Enabled(!recursive)
      .Tooltip(recursive ? "'" + name + "' already contains this Blueprint" : "");
}

static void AddBlueprintItems(UIMenuModel& OutMenu, const WeakObjectPtr<OutlinerTab>& InOwner, const WeakObjectPtr<Node>& InParent) {
    Array<Asset*> blueprints = AssetManager::Get().GetAssetsOfClass(Blueprint::StaticClass());
    blueprints.Sort([](Asset* const& InA, Asset* const& InB) { return InA->GetDisplayName() < InB->GetDisplayName(); });
    for (Asset* blueprint : blueprints) {
        AddAssetItem(OutMenu, InOwner, InParent, blueprint->GetId());
    }
}

static bool HasBlueprints() {
    return !AssetManager::Get().GetAssetsOfClass(Blueprint::StaticClass()).IsEmpty();
}

static void BuildAllClassesMenu(UIMenuModel& OutMenu, const WeakObjectPtr<OutlinerTab>& InOwner, const WeakObjectPtr<Node>& InParent) {
    OutMenu.Searchable("Search all classes");

    if (HasBlueprints()) {
        OutMenu.Section("Blueprints");
        AddBlueprintItems(OutMenu, InOwner, InParent);
    }

    const String editorModule = OutlinerTab::StaticClass().GetModuleName();
    Array<Class> classes = Class::GetSubclassesOf(Node::StaticClass());
    classes.Filter([&](const Class& InClass) { return InClass.GetModuleName() != editorModule; })
           .Sort([](const Class& InA, const Class& InB) { return InA.Name < InB.Name; });

    OutMenu.Section("Classes");
    for (const Class& nodeClass : classes) {
        AddClassItem(OutMenu, InOwner, InParent, nodeClass);
    }
}

static void BuildAllBlueprintsMenu(UIMenuModel& OutMenu, const WeakObjectPtr<OutlinerTab>& InOwner, const WeakObjectPtr<Node>& InParent) {
    OutMenu.Searchable("Search all Blueprints");
    AddBlueprintItems(OutMenu, InOwner, InParent);
}

static void BuildRecentItems(UIMenuModel& OutMenu, const WeakObjectPtr<OutlinerTab>& InOwner, const WeakObjectPtr<Node>& InParent) {
    UIMenuModel recent;
    for (const EditorRecentNode& node : EditorCache::Get().RecentNodes) {
        if (node.AssetId.IsValid()) {
            AddAssetItem(recent, InOwner, InParent, node.AssetId);
        } else {
            AddClassItem(recent, InOwner, InParent, node.NodeClass);
        }
    }
    if (!recent.IsEmpty()) {
        OutMenu.Section("Recent");
        OutMenu.Append(recent);
    }
}

void BuildAddChildMenu(UIMenuModel& OutMenu, const WeakObjectPtr<OutlinerTab>& InOwner, const WeakObjectPtr<Node>& InParent) {
    const auto addCategory = [&](const String& InLabel, VectorImage* InIcon, const Array<String>& InClassNames) {
        OutMenu.Submenu(InLabel, [InOwner, InParent, InClassNames](UIMenuModel& OutSub) {
            for (const String& name : InClassNames) {
                AddClassItem(OutSub, InOwner, InParent, name);
            }
        }).Icon(InIcon);
    };

    addCategory("3D", EditorIcons::GetNodeIcon(Class("Node3D")),
                {"Node3D", "StaticMeshNode", "SkeletonNode", "SkeletalMeshNode", "CameraNode", "CameraController"});
    OutMenu.Submenu("Basic Shapes", [InOwner, InParent](UIMenuModel& OutSub) {
        for (const BasicShape& shape : GetBasicShapes()) {
            AddAssetItem(OutSub, InOwner, InParent, shape.MeshId);
        }
    }).Icon(EditorIcons::Mesh());
    addCategory("Lights", EditorIcons::PointLight(),
                {"DirectionalLightNode", "PointLightNode", "SpotLightNode", "AmbientLightNode"});
    addCategory("Visual Effects", EditorIcons::Particles(),
                {"ParticleSystemEmitterNode", "PostProcessVolumeNode", "DecalNode", "SkyboxNode"});
    addCategory("Physics", EditorIcons::RigidBody(),
                {"RigidBodyNode", "CharacterNode", "BoxShapeNode", "SphereShapeNode", "CapsuleShapeNode", "CylinderShapeNode"});
    addCategory("UI", EditorIcons::GetNodeIcon(Class("UINode")),
                {"UICanvas", "UIVStack", "UIHStack", "UIGrid", "UILabel", "UIButton", "UIImage", "UIRoundedQuad",
                 "UIScrollArea", "UICheckbox", "UITextArea"});

    OutMenu.Separator();
    OutMenu.Submenu("All Classes", [InOwner, InParent](UIMenuModel& OutSub) { BuildAllClassesMenu(OutSub, InOwner, InParent); })
        .Icon(EditorIcons::Node());
    const bool hasBlueprints = HasBlueprints();
    OutMenu.Submenu("All Blueprints", [InOwner, InParent](UIMenuModel& OutSub) { BuildAllBlueprintsMenu(OutSub, InOwner, InParent); })
        .Icon(EditorIcons::GetAssetIcon(Blueprint::StaticClass()))
        .Enabled(hasBlueprints)
        .Tooltip(hasBlueprints ? "" : "This project has no Blueprints yet");

    BuildRecentItems(OutMenu, InOwner, InParent);
}
