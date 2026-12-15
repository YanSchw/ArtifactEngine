#include "ShaderGraphCanvasTab.h"

#include "Graph/GraphEditorView.h"
#include "MajorTab.h"
#include "ShaderGraphEditorTab.h"
#include "UI/EditorIcons.h"
#include "Assets/ShaderGraph.h"
#include "Graph/ShaderGraphNodes.h"
#include "Details/ShaderGraphNodeDetailsCustomization.h"

ShaderGraphCanvasTab::ShaderGraphCanvasTab() {
    m_View = Add<GraphEditorView>();
    m_View->Fill();

    m_View->OnGraphChanged = [this] {
        if (ShaderGraphEditorTab* owner = Cast<ShaderGraphEditorTab>(GetMajorTab())) {
            owner->RequestRecompile();
        }
    };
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
    m_View->OnSaveRequested = [this] {
        if (ShaderGraphEditorTab* owner = Cast<ShaderGraphEditorTab>(GetMajorTab())) {
            owner->Save();
        }
    };
    SetUpPinEditors();
}

static bool FindMaterialInput(const ShaderGraph& InGraph, const String& InName, ShaderValueType& OutType) {
    for (const ShaderGraphProperty& input : InGraph.GetDeclaredInputs()) {
        if (input.Name == InName && !input.IsTexture()) {
            OutType = input.Type;
            return true;
        }
    }
    return false;
}

void ShaderGraphCanvasTab::RecordPinEdit(const String& InTitle, Object* InObject) {
    if (ShaderGraphEditorTab* owner = Cast<ShaderGraphEditorTab>(GetMajorTab())) {
        owner->BeginTransaction(InTitle, InObject);
    }
}

void ShaderGraphCanvasTab::SetUpPinEditors() {
    m_View->GetPinEditorWidth = [this](GraphNode& InNode, const GraphPin& InPin) -> float {
        ShaderGraph* graph = m_ShaderGraph.Get();
        ShaderValueType type = ShaderValueType::Float;
        if (!graph) {
            return 0.0f;
        }
        if (Cast<ShaderGraphOutputNode>(&InNode)) {
            return FindMaterialInput(*graph, InPin.Name, type) ? ShaderGraphNodeDetailsCustomization::GetInlineValueWidth(type) : 0.0f;
        }
        const ShaderGraphNode* node = Cast<ShaderGraphNode>(&InNode);
        if (!node || !node->GetImplicitInput(InPin).empty() || !ShaderValue::ParseGlslType(InPin.TypeName, type)) {
            return 0.0f;
        }
        return ShaderGraphNodeDetailsCustomization::GetInlineValueWidth(type);
    };

    m_View->BuildPinEditor = [this](UINode& InHost, GraphNode& InNode, const GraphPin& InPin) {
        ShaderGraph* graph = m_ShaderGraph.Get();
        ShaderValueType type = ShaderValueType::Float;
        const String pinName = InPin.Name;
        const String title = InNode.GetPinLabel(InPin);
        const WeakObjectPtr<ShaderGraph> weakGraph = graph;

        if (graph && Cast<ShaderGraphOutputNode>(&InNode) && FindMaterialInput(*graph, pinName, type)) {
            ShaderGraphNodeDetailsCustomization::BuildInlineValueEditor(InHost, type, title,
                [weakGraph, pinName]() -> Vec4 {
                    ShaderGraph* current = weakGraph.Get();
                    return current ? current->GetInputValue(pinName) : Vec4(0.0f);
                },
                [this, weakGraph, pinName, title](const Vec4& InValue) {
                    if (ShaderGraph* current = weakGraph.Get()) {
                        RecordPinEdit("Edit " + title, current);
                        current->SetInputValue(pinName, InValue);
                    }
                });
            return;
        }

        ShaderValue::ParseGlslType(InPin.TypeName, type);
        const uint64_t nodeId = InNode.NodeId;
        const auto findPin = [weakGraph, nodeId, pinName]() -> GraphPin* {
            ShaderGraph* current = weakGraph.Get();
            GraphNode* node = current && current->GetGraph() ? current->GetGraph()->FindNode(nodeId) : nullptr;
            return node ? node->FindPin(pinName, GraphPinDirection::Input) : nullptr;
        };
        ShaderGraphNodeDetailsCustomization::BuildInlineValueEditor(InHost, type, title,
            [findPin]() -> Vec4 {
                GraphPin* pin = findPin();
                return pin ? pin->DefaultValue : Vec4(0.0f);
            },
            [this, weakGraph, findPin, title](const Vec4& InValue) {
                GraphPin* pin = findPin();
                ShaderGraph* current = weakGraph.Get();
                if (!pin || !current) {
                    return;
                }
                RecordPinEdit("Edit " + title, current->GetGraph());
                pin->DefaultValue = InValue;
                if (ShaderGraphEditorTab* owner = Cast<ShaderGraphEditorTab>(GetMajorTab())) {
                    owner->RequestRecompile();
                }
            });
    };
}

void ShaderGraphCanvasTab::SetShaderGraph(ShaderGraph* InShaderGraph) {
    m_ShaderGraph = InShaderGraph;
    m_View->SetGraph(InShaderGraph ? InShaderGraph->GetGraph() : nullptr);
}

VectorImage* ShaderGraphCanvasTab::GetTabIcon() const {
    return EditorIcons::GraphEditor();
}
