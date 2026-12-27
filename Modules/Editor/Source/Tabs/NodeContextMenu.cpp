#include "NodeContextMenu.h"
#include "AddChildMenu.h"
#include "EditorPlayFromHereHook.h"
#include "MajorTab.h"
#include "OutlinerTab.h"
#include "SceneEditorTab.h"
#include "Assets/Blueprint.h"
#include "Core/EngineConfig.h"
#include "Core/Log.h"
#include "GameFramework/Node.h"
#include "UI/EditorIcons.h"
#include "UI/EditorStyle.h"
#include "UI/UIContextMenu.h"

static void AddNodeItems(UIMenuModel& OutMenu, OutlinerTab& InOutliner, Node& InNode) {
    const bool isAssetRoot = InOutliner.GetMajorTab() && InOutliner.GetMajorTab()->IsAssetRootNode(&InNode);

    const WeakObjectPtr<OutlinerTab> owner = &InOutliner;
    const WeakObjectPtr<Node> target = &InNode;

    OutMenu.Section(InNode.GetName());
    OutMenu.Item("Rename", [owner, target] {
        if (owner.Get() && target.Get()) {
            owner.Get()->BeginRename(target.Get());
        }
    }).Shortcut("F2").Icon(EditorIcons::GetNodeIcon(InNode.GetClass()));
    OutMenu.Item("Enabled", [owner, target] {
        if (owner.Get() && target.Get()) {
            owner.Get()->RecordEdit("Edit Enabled", target.Get());
            target.Get()->SetEnabled(!target.Get()->IsSelfEnabled());
        }
    }).Checked(InNode.IsSelfEnabled()).Tooltip("Disabled nodes and their children stop updating and rendering");
    if (InNode.HasChildren()) {
        const bool expanded = InOutliner.IsExpanded(&InNode);
        OutMenu.Item(expanded ? "Collapse" : "Expand", [owner, target] {
            if (owner.Get() && target.Get()) {
                owner.Get()->ToggleExpanded(target.Get());
            }
        }).Icon(InOutliner.GetArrowIcon(expanded));
    }
    if (InOutliner.GetMode() == OutlinerMode::Animation) {
        OutMenu.Item("Root of Animation", [owner, target] {
            if (owner.Get() && target.Get()) {
                owner.Get()->SetAnimationRoot(target.Get());
            }
        }).Checked(InOutliner.IsAnimationRoot(&InNode))
          .Icon(EditorIcons::Animation())
          .Tooltip("Keyframe paths are stored relative to this node");
    }

    OutMenu.Separator();
    OutMenu.Item("Copy", [owner] {
        if (owner.Get()) {
            owner.Get()->CopySelection();
        }
    }).Shortcut(EditorStyle::CommandKey + "+C").Enabled(InOutliner.HasCopyableSelection());
    OutMenu.Item("Paste", [owner, target] {
        if (owner.Get() && target.Get()) {
            owner.Get()->PasteInto(target.Get()->GetParent());
        }
    }).Shortcut(EditorStyle::CommandKey + "+V")
      .Enabled(OutlinerTab::ClipboardHasNodes())
      .Tooltip("Pastes the copied nodes next to " + InNode.GetName());
    OutMenu.Item("Duplicate", [owner] {
        if (owner.Get()) {
            owner.Get()->DuplicateSelection();
        }
    }).Shortcut(EditorStyle::CommandKey + "+D").Enabled(InOutliner.HasCopyableSelection());

    OutMenu.Separator();
    OutMenu.Submenu("Add Child", [owner, target](UIMenuModel& OutSub) { BuildAddChildMenu(OutSub, owner, target); })
        .Tooltip("Attach a new node to " + InNode.GetName());
    OutMenu.Item("Create Blueprint...", [owner, target] {
        Node* bound = target.Get();
        if (!bound) {
            return;
        }
        Blueprint* blueprint = Blueprint::CreateFromNode(*bound, EngineConfig::GetProjectContentDir() + "/Blueprints",
                                                         bound->GetName());
        if (blueprint) {
            AE_INFO("Created blueprint '{0}'", blueprint->GetDisplayName());
        }
    }).Enabled(!InNode.IsInherited() && InNode.GetParent() != nullptr)
      .Tooltip("Saves this node and its children as a reusable Blueprint asset");
    OutMenu.Separator();
    OutMenu.Item("Delete", [owner, target] {
        if (owner.Get() && target.Get()) {
            owner.Get()->RecordEdit("Delete", target.Get()->GetParent());
            target.Get()->Destroy();
        }
    }).Enabled(!InNode.IsInherited() && !isAssetRoot)
      .Tooltip(isAssetRoot            ? "The root node cannot be deleted"
               : InNode.IsInherited() ? "Inherited nodes are owned by the class or Blueprint that creates them"
                                      : "Destroys the node and everything under it");
}

static void AddPlayFromHereItem(UIMenuModel& OutMenu, MajorTab& InDocument, const Vec3& InWorldPosition) {
    const WeakObjectPtr<SceneEditorTab> scene = InDocument.As<SceneEditorTab>();
    Array<Class> hookClasses = Class::GetSubclassesOf(EditorPlayFromHereHook::StaticClass());
    hookClasses.Filter([](const Class& InClass) { return InClass.IsDefaultConstructable(); });

    OutMenu.Submenu("Play From Here", [scene, hookClasses, InWorldPosition](UIMenuModel& OutSub) {
        for (const Class& hookClass : hookClasses) {
            const SharedObjectPtr<EditorPlayFromHereHook> hook = Object::Create<EditorPlayFromHereHook>(hookClass);
            OutSub.Item(hook->GetDisplayName(), [scene, hook, InWorldPosition] {
                if (scene.Get()) {
                    scene.Get()->PlayInEditor(PlayState::Playing, hook.Get(), InWorldPosition);
                }
            });
        }
    }).Icon(EditorIcons::Play())
      .Enabled(scene.Get() && !hookClasses.IsEmpty())
      .Tooltip(!scene.Get()            ? "Only scenes can be played"
               : hookClasses.IsEmpty() ? "This project has no EditorPlayFromHereHook subclass"
                                       : "Starts Play In Editor at this position");
}

void OpenNodeContextMenu(UINode& InAnchor, const Vec2& InCursorPos, MajorTab& InDocument, Node* InNode,
                         const Vec3& InWorldPosition) {
    UIMenuModel menu;
    OutlinerTab* outliner = Cast<OutlinerTab>(InDocument.FindMinorTab(OutlinerTab::StaticClass()));
    if (outliner && InNode) {
        AddNodeItems(menu, *outliner, *InNode);
        menu.Separator();
    }
    AddPlayFromHereItem(menu, InDocument, InWorldPosition);
    UIContextMenu::OpenAt(InAnchor, InCursorPos, menu);
}
