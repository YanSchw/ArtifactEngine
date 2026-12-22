#include "ShaderGraphNodeDetailsCustomization.h"
#include "DetailsCategory.h"
#include "DetailsRow.h"
#include "Tabs/DetailsTab.h"
#include "Tabs/MajorTab.h"
#include "UI/UICheckbox.h"
#include "UI/UIColorSwatch.h"
#include "UI/UIDragNumber.h"
#include "UI/EditorStyle.h"
#include "GameFramework/UILabel.h"
#include "GameFramework/UIStack.h"
#include "GameFramework/UIHStack.h"
#include "Assets/ShaderGraph.h"
#include "Graph/NodeGraph.h"
#include "Graph/ShaderGraphNodes.h"

float ShaderGraphNodeDetailsCustomization::GetInlineValueWidth(ShaderValueType InType) {
    switch (InType) {
        case ShaderValueType::Bool:  return 18.0f;
        case ShaderValueType::Color: return 40.0f;
        case ShaderValueType::Float:
        case ShaderValueType::Int:
        case ShaderValueType::UInt:  return 52.0f;
        case ShaderValueType::Vec2:  return 2.0f * 48.0f;
        case ShaderValueType::Vec3:  return 3.0f * 48.0f;
        case ShaderValueType::Vec4:  return 4.0f * 46.0f;
        case ShaderValueType::Texture2D: break;
    }
    return 0.0f;
}

void ShaderGraphNodeDetailsCustomization::BuildInlineValueEditor(UINode& InHost, ShaderValueType InType, const String& InTitle,
                                                                 const std::function<Vec4()>& InGet,
                                                                 const std::function<void(const Vec4&)>& InSet) {
    if (InType == ShaderValueType::Bool) {
        UICheckbox* checkbox = InHost.Add<UICheckbox>();
        checkbox->Anchor = checkbox->Pivot = Vec2(0.0f, 0.5f);
        checkbox->Bind = [checkbox, InGet] { checkbox->IsOn = InGet().x != 0.0f; };
        checkbox->Changed = [InSet](bool InOn) { InSet(Vec4(InOn ? 1.0f : 0.0f)); };
        return;
    }
    if (InType == ShaderValueType::Color) {
        UIColorSwatch* swatch = InHost.Add<UIColorSwatch>();
        swatch->Fill();
        swatch->Title = InTitle;
        swatch->Get = [InGet]() -> Color { return InGet(); };
        swatch->Set = [InSet](const Color& InValue) { InSet(InValue); };
        return;
    }

    static const char* s_Names[] = { "X", "Y", "Z", "W" };
    const Vec4 colors[4] = { EditorStyle::TransformX, EditorStyle::TransformY, EditorStyle::TransformZ, EditorStyle::TextDim };
    const uint32_t components = ShaderValue::GetComponentCount(InType);
    UIHStack* stack = InHost.Add<UIHStack>();
    stack->Fill();
    stack->Gap = 2.0f;
    for (uint32_t i = 0; i < components; i++) {
        UIDragNumber* drag = stack->Add<UIDragNumber>();
        drag->Size = { UIValue::Rel(1.0f / (float)components), 1.0_rel };
        if (components > 1) {
            drag->Prefix = s_Names[i];
            drag->PrefixColor = colors[i];
        }
        drag->Integer = !ShaderValue::IsFloatBased(InType);
        if (InType == ShaderValueType::UInt) {
            drag->MinValue = 0.0;
        }
        drag->Get = [InGet, i]() -> double { return (double)InGet()[i]; };
        drag->Set = [InGet, InSet, i](double InValue) {
            Vec4 value = InGet();
            value[i] = (float)InValue;
            InSet(value);
        };
    }
}

void ShaderGraphNodeDetailsCustomization::AddValueRows(UINode& InParent, DetailsTab& InTab, const String& InLabel, int32_t InDepth,
                                                       ShaderValueType InType, const std::function<Vec4()>& InGet,
                                                       const std::function<void(const Vec4&)>& InSet,
                                                       const std::function<void(DetailsRow&)>& InConfigureRow) {
    const auto addRow = [&](UINode& InHost, const String& InRowLabel, int32_t InRowDepth) -> DetailsRow& {
        DetailsRow& row = AddRow(InHost, InTab, InRowLabel, InRowDepth);
        if (InConfigureRow) {
            InConfigureRow(row);
        }
        return row;
    };

    if (InType == ShaderValueType::Bool) {
        UICheckbox* checkbox = addRow(InParent, InLabel, InDepth).GetValueHost()->Add<UICheckbox>();
        checkbox->Anchor = checkbox->Pivot = Vec2(0.0f, 0.5f);
        checkbox->Bind = [checkbox, InGet] { checkbox->IsOn = InGet().x != 0.0f; };
        checkbox->Changed = [InSet](bool InOn) { InSet(Vec4(InOn ? 1.0f : 0.0f)); };
        return;
    }

    if (InType == ShaderValueType::Color) {
        UIColorSwatch* swatch = addRow(InParent, InLabel, InDepth).GetValueHost()->Add<UIColorSwatch>();
        swatch->Fill();
        swatch->Title = InLabel;
        swatch->Get = [InGet]() -> Color { return InGet(); };
        swatch->Set = [InSet](const Color& InValue) { InSet(InValue); };
        return;
    }

    static const char* s_Axes[] = { "X", "Y", "Z", "W" };
    const uint32_t components = ShaderValue::GetComponentCount(InType);
    UINode* host = &InParent;
    int32_t depth = InDepth;
    if (components > 1) {
        host = AddCategory(InParent, InTab, InLabel, InDepth).GetBody();
        depth = InDepth + 1;
    }
    for (uint32_t i = 0; i < components; i++) {
        UIDragNumber* drag = addRow(*host, components == 1 ? InLabel : String(s_Axes[i]), depth).GetValueHost()->Add<UIDragNumber>();
        drag->Fill();
        drag->Integer = !ShaderValue::IsFloatBased(InType);
        if (InType == ShaderValueType::UInt) {
            drag->MinValue = 0.0;
        }
        drag->Get = [InGet, i]() -> double { return (double)InGet()[i]; };
        drag->Set = [InGet, InSet, i](double InValue) {
            Vec4 value = InGet();
            value[i] = (float)InValue;
            InSet(value);
        };
    }
}

bool ShaderGraphNodeDetailsCustomization::FindMaterialInput(const ShaderGraph& InGraph, const String& InName, ShaderValueType& OutType) {
    for (const ShaderGraphProperty& input : InGraph.GetDeclaredInputs()) {
        if (input.Name == InName && !input.IsTexture()) {
            OutType = input.Type;
            return true;
        }
    }
    return false;
}

void ShaderGraphNodeDetailsCustomization::BuildContent(UINode& InList, Object* InObject, DetailsTab& InTab) {
    GraphNodeDetailsCustomization::BuildContent(InList, InObject, InTab);

    ShaderGraphNode* node = Cast<ShaderGraphNode>(InObject);
    MajorTab* major = InTab.GetMajorTab();
    ShaderGraph* shaderGraph = major ? Cast<ShaderGraph>(major->GetEditedAsset()) : nullptr;
    NodeGraph* graph = shaderGraph ? shaderGraph->GetGraph() : nullptr;
    if (!node || !graph) {
        return;
    }

    UINode* body = nullptr;
    const WeakObjectPtr<ShaderGraphNode> weakNode = node;
    const WeakObjectPtr<NodeGraph> weakGraph = graph;
    const WeakObjectPtr<ShaderGraph> weakShaderGraph = shaderGraph;
    const bool isOutput = Cast<ShaderGraphOutputNode>(node) != nullptr;
    for (const SharedObjectPtr<GraphPin>& pin : node->Pins) {
        ShaderValueType type = ShaderValueType::Float;
        if (!pin->IsInput() || graph->IsPinConnected(*node, *pin) || !ShaderValue::ParseGlslType(pin->TypeName, type)
            || type == ShaderValueType::Texture2D) {
            continue;
        }
        if (isOutput && !FindMaterialInput(*shaderGraph, pin->Name, type)) {
            continue;
        }
        if (!body) {
            body = AddCategory(InList, InTab, "Inputs", 0).GetBody();
        }
        const String pinName = pin->Name;
        const String label = node->GetPinLabel(*pin);
        if (isOutput) {
            AddValueRows(*body, InTab, label, 0, type,
                [weakShaderGraph, pinName]() -> Vec4 {
                    ShaderGraph* current = weakShaderGraph.Get();
                    return current ? current->GetInputValue(pinName) : Vec4(0.0f);
                },
                [weakShaderGraph, pinName, label, tab = &InTab](const Vec4& InValue) {
                    if (ShaderGraph* current = weakShaderGraph.Get()) {
                        tab->RecordEdit("Edit " + label, current);
                        current->SetInputValue(pinName, InValue);
                    }
                });
            continue;
        }
        AddValueRows(*body, InTab, label, 0, type,
            [weakNode, pinName]() -> Vec4 {
                ShaderGraphNode* current = weakNode.Get();
                GraphPin* target = current ? current->FindPin(pinName, GraphPinDirection::Input) : nullptr;
                return target ? target->DefaultValue : Vec4(0.0f);
            },
            [weakNode, weakGraph, pinName, label, tab = &InTab](const Vec4& InValue) {
                ShaderGraphNode* current = weakNode.Get();
                GraphPin* target = current ? current->FindPin(pinName, GraphPinDirection::Input) : nullptr;
                if (!target || !weakGraph.Get()) {
                    return;
                }
                tab->RecordEdit("Edit " + label, weakGraph.Get());
                target->DefaultValue = InValue;
                if (MajorTab* owner = tab->GetMajorTab()) {
                    owner->OnObjectEdited(current);
                }
            });
    }
}
