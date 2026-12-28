#include "NodePicking.h"
#include "MajorTab.h"
#include "GameFramework/Node.h"

static bool IsPlacedBlueprint(const MajorTab& InDocument, Node* InNode) {
    return InNode->GetBlueprintId().IsValid() && !InDocument.IsAssetRootNode(InNode);
}

Node* ResolvePickedNode(const MajorTab& InDocument, Node* InPicked) {
    Node* target = InPicked;
    for (Node* node = InPicked; node; node = node->GetParent()) {
        if (InDocument.IsSelected(node)) {
            return target;
        }
        if (IsPlacedBlueprint(InDocument, node)) {
            target = node;
        }
    }
    return target;
}

Node* FindOwningBlueprint(const MajorTab& InDocument, const Node& InNode) {
    for (Node* node = InNode.GetParent(); node; node = node->GetParent()) {
        if (IsPlacedBlueprint(InDocument, node)) {
            return node;
        }
    }
    return nullptr;
}

void SelectPickedNode(MajorTab& InDocument, Node* InPicked, bool InToggle) {
    Node* target = ResolvePickedNode(InDocument, InPicked);
    if (!target) {
        if (!InToggle) {
            InDocument.ClearSelection();
        }
        return;
    }
    if (!InToggle) {
        InDocument.SetSelection(target);
        return;
    }

    Node* blueprint = FindOwningBlueprint(InDocument, *target);
    if (blueprint && !InDocument.IsSelected(target)) {
        InDocument.RemoveFromSelection(blueprint);
    }
    InDocument.ToggleSelection(target);
}
