#include "EventGraphTab.h"
#include "MajorTab.h"
#include "SceneEditorTab.h"
#include "BlueprintEditorTab.h"
#include "Graph/GraphEditorView.h"
#include "UI/UIDockNode.h"
#include "UI/EditorIcons.h"
#include "Assets/NodeAsset.h"
#include "GameFramework/Node.h"
#include "Scripting/EventGraph.h"
#include "Scripting/EventGraphNode.h"
#include "Details/DetailsCustomization.h"
#include "Object/Property.h"

EventGraphTab::EventGraphTab() {
    m_View = Add<GraphEditorView>();
    m_View->Fill();
    m_View->OnGraphChanged = [this] { AdoptGraph(); };
    m_View->OnSelectionChanged = [this] {
        MajorTab* owner = GetMajorTab();
        if (!owner) {
            return;
        }
        Array<Object*> selection;
        for (GraphNode* node : m_View->GetSelectedNodes()) {
            selection.Add(node);
        }
        owner->SetSelection(selection);
    };
    m_View->OnSaveRequested = [this] { SaveAsset(); };
    SetUpPinEditors();
}

static float InlineEditorWidth(Property* InProperty) {
    if (Cast<BoolProperty>(InProperty)) {
        return 18.0f;
    }
    if (Cast<IntProperty>(InProperty) || Cast<FloatProperty>(InProperty)) {
        return 56.0f;
    }
    if (Cast<StringProperty>(InProperty) || Cast<EnumProperty>(InProperty)) {
        return 110.0f;
    }
    if (Cast<SubclassOfProperty>(InProperty)) {
        return 130.0f;
    }
    if (StructProperty* structProperty = Cast<StructProperty>(InProperty)) {
        const String& type = structProperty->InnerStructTypename;
        if (type == "Vec2" || type == "Vec3" || type == "Vec4") {
            return (float)(type.back() - '0') * 48.0f;
        }
        if (type == "Color") {
            return 40.0f;
        }
    }
    return 0.0f;
}

void EventGraphTab::SetUpPinEditors() {
    m_View->GetPinEditorWidth = [this](GraphNode& InNode, const GraphPin& InPin) -> float {
        EventGraphNode* node = Cast<EventGraphNode>(&InNode);
        if (!node) {
            return 0.0f;
        }
        const String key = std::to_string((uintptr_t)node) + ":" + InPin.Name + ":" + InPin.TypeName;
        if (const float* cached = m_PinEditorWidths.Find(key)) {
            return *cached;
        }
        float width = 0.0f;
        if (node->HasEditableDefault(InPin)) {
            const std::shared_ptr<void> frame = node->MakeFrame();
            width = InlineEditorWidth(node->GetPinValue(frame.get(), InPin.Name).ValueProperty);
        }
        m_PinEditorWidths[key] = width;
        return width;
    };

    m_View->BuildPinEditor = [this](UINode& InHost, GraphNode& InNode, const GraphPin& InPin) {
        EventGraphNode* node = Cast<EventGraphNode>(&InNode);
        if (!node) {
            return;
        }
        const std::shared_ptr<void> frame = node->MakeFrame();
        Property* property = node->GetPinValue(frame.get(), InPin.Name).ValueProperty;
        const String pinName = InPin.Name;
        const String label = node->GetPinLabel(InPin);
        const WeakObjectPtr<Object> weakNode = node;

        DetailsEditHandler handler;
        handler.BeginEdit = [this, label] {
            if (MajorTab* owner = GetMajorTab(); owner && m_Graph) {
                owner->BeginTransaction("Edit " + label, m_Graph.Get());
            }
        };
        handler.CommitEdit = [this, weakNode, pinName] {
            if (EventGraphNode* edited = Cast<EventGraphNode>(weakNode.Get())) {
                edited->CommitDefaultValue(pinName);
                AdoptGraph();
            }
        };
        const uint64_t offset = DetailsCustomization::MakeExternalOffset(
            std::to_string((uintptr_t)node) + ":" + pinName + ":inline", [pinName](Object* InTarget) -> void* {
                EventGraphNode* target = Cast<EventGraphNode>(InTarget);
                return target ? target->GetDefaultValuePtr(pinName) : nullptr;
            });
        DetailsCustomization::BuildValueEditor(InHost, weakNode, offset, property, handler, label);
    };
}

VectorImage* EventGraphTab::GetTabIcon() const {
    return EditorIcons::GraphEditor();
}

void EventGraphTab::OnBind() {
    SyncGraph();
    MinorTab::OnBind();
    if (m_PendingReveal != 0) {
        m_View->FocusNode(m_PendingReveal);
        m_PendingReveal = 0;
    }
}

void EventGraphTab::RevealNode(uint64_t InNodeId) {
    m_PendingReveal = InNodeId;
    if (UIDockNode* dock = GetDockNode()) {
        dock->SetActiveTab(this);
    }
}

EventGraphTab* EventGraphTab::FindIn(UINode& InMajorTab) {
    for (uint32_t i = 0; i < InMajorTab.GetChildCount(); i++) {
        Node* child = InMajorTab.GetChild((int)i);
        if (EventGraphTab* tab = Cast<EventGraphTab>(child)) {
            return tab;
        }
        if (UINode* node = Cast<UINode>(child)) {
            if (EventGraphTab* nested = FindIn(*node)) {
                return nested;
            }
        }
    }
    return nullptr;
}

void EventGraphTab::SyncGraph() {
    MajorTab* owner = GetMajorTab();
    NodeAsset* asset = owner ? Cast<NodeAsset>(owner->GetEditedAsset()) : nullptr;
    Node* root = owner ? owner->GetAssetRootNode() : nullptr;
    m_View->PaletteContext = root;
    if (!asset) {
        return;
    }
    const bool assetChanged = m_Asset.Get() != asset;
    EventGraph* stored = asset->GetEventGraph();
    if (!assetChanged && (!stored || stored == m_Graph.Get())) {
        return;
    }
    m_Asset = asset;
    m_Graph = stored ? stored : Object::Create<EventGraph>();
    if (root) {
        m_Graph->SelfClass = root->GetClass().Name;
    }
    m_Graph->RefreshNodes();
    m_View->SetGraph(SharedObjectPtr<NodeGraph>(m_Graph.Get()));
}

void EventGraphTab::AdoptGraph() {
    NodeAsset* asset = Cast<NodeAsset>(m_Asset.Get());
    if (asset && m_Graph && asset->GetEventGraph() != m_Graph.Get()) {
        asset->SetEventGraph(m_Graph.Get());
    }
}

void EventGraphTab::SaveAsset() {
    if (SceneEditorTab* scene = Cast<SceneEditorTab>(GetMajorTab())) {
        scene->Save();
    } else if (BlueprintEditorTab* blueprint = Cast<BlueprintEditorTab>(GetMajorTab())) {
        blueprint->Save();
    }
}
