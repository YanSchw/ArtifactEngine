#include "ShaderGraphDetailsCustomization.h"

#include "DetailsCategory.h"
#include "DetailsRow.h"
#include "Tabs/DetailsTab.h"
#include "Tabs/MajorTab.h"
#include "UI/UICheckbox.h"
#include "UI/UIDropdown.h"
#include <memory>

static String GetShaderStateLabel(const String& InState) {
    if (InState == "blend") return "Blend Mode";
    if (InState == "cull") return "Cull Mode";
    if (InState == "depth") return "Depth Test";
    if (InState == "frontface") return "Front Face";
    if (InState == "renderpath") return "Render Path";
    return InState;
}

static void EditShaderGraph(DetailsTab& InTab, const WeakObjectPtr<ShaderGraph>& InGraph, const String& InLabel,
                            const std::function<void(ShaderGraph&)>& InEdit) {
    ShaderGraph* graph = InGraph.Get();
    if (!graph) {
        return;
    }
    InTab.RecordEdit("Edit " + InLabel, graph);
    InEdit(*graph);
    if (MajorTab* owner = InTab.GetMajorTab()) {
        owner->OnObjectEdited(graph);
    }
}

void ShaderGraphDetailsCustomization::BuildContent(UINode& InList, Object* InObject, DetailsTab& InTab) {
    ShaderGraph* graph = Cast<ShaderGraph>(InObject);
    if (!graph) {
        return;
    }

    UINode& shader = *AddCategory(InList, InTab, "Shader", 0).GetBody();
    AddDomainRow(shader, InTab, *graph);
    for (const String& state : graph->GetStateNames()) {
        AddStateRow(shader, InTab, *graph, state);
    }

    if (graph->GetSupportedFlags().IsEmpty()) {
        return;
    }
    UINode& targets = *AddCategory(InList, InTab, "Surface Targets", 0).GetBody();
    for (ShaderGraphFlag flag : graph->GetSupportedFlags()) {
        AddFlagRow(targets, InTab, *graph, flag);
    }
}

void ShaderGraphDetailsCustomization::AddDomainRow(UINode& InBody, DetailsTab& InTab, ShaderGraph& InGraph) {
    const WeakObjectPtr<ShaderGraph> weak(&InGraph);
    const String label = "Shader Domain";
    const auto paths = std::make_shared<Array<String>>();

    UIDropdown* dropdown = AddRow(InBody, InTab, label, 0).GetValueHost()->Add<UIDropdown>();
    dropdown->Fill();
    dropdown->GetOptions = [paths] {
        Array<UIDropdownOption> options;
        paths->Clear();
        for (const ShaderTemplateInfo& info : ShaderTemplate::FindAll()) {
            paths->Add(info.Path);
            options.Add(info.DisplayName);
        }
        return options;
    };
    dropdown->GetSelectedLabel = [weak] {
        ShaderGraph* current = weak.Get();
        return current ? current->GetTemplate().GetDisplayName() : String();
    };
    dropdown->GetSelectedIndex = [weak, paths] {
        ShaderGraph* current = weak.Get();
        return current ? paths->IndexOf(current->GetTemplatePath()) : -1;
    };
    dropdown->SelectionChanged = [weak, label, paths, tab = &InTab](int32_t InIndex) {
        if (InIndex >= 0 && InIndex < paths->Size()) {
            EditShaderGraph(*tab, weak, label, [&](ShaderGraph& InCurrent) { InCurrent.SetTemplatePath((*paths)[InIndex]); });
        }
    };
}

void ShaderGraphDetailsCustomization::AddStateRow(UINode& InBody, DetailsTab& InTab, ShaderGraph& InGraph, const String& InState) {
    const WeakObjectPtr<ShaderGraph> weak(&InGraph);
    const String label = GetShaderStateLabel(InState);
    const Array<String> values = InGraph.GetStateOptions(InState);

    UIDropdown* dropdown = AddRow(InBody, InTab, label, 0).GetValueHost()->Add<UIDropdown>();
    dropdown->Fill();
    dropdown->GetOptions = [values] {
        Array<UIDropdownOption> options;
        for (const String& value : values) {
            options.Add(value);
        }
        return options;
    };
    dropdown->GetSelectedLabel = [weak, InState] {
        ShaderGraph* current = weak.Get();
        return current ? current->GetStateValue(InState) : String();
    };
    dropdown->GetSelectedIndex = [weak, InState, values] {
        ShaderGraph* current = weak.Get();
        return current ? values.IndexOf(current->GetStateValue(InState)) : -1;
    };
    dropdown->SelectionChanged = [weak, InState, label, values, tab = &InTab](int32_t InIndex) {
        if (InIndex >= 0 && InIndex < values.Size()) {
            EditShaderGraph(*tab, weak, label, [&](ShaderGraph& InCurrent) { InCurrent.SetStateValue(InState, values[InIndex]); });
        }
    };
}

void ShaderGraphDetailsCustomization::AddFlagRow(UINode& InBody, DetailsTab& InTab, ShaderGraph& InGraph, ShaderGraphFlag InFlag) {
    const WeakObjectPtr<ShaderGraph> weak(&InGraph);
    const String label = ShaderGraphFlags::GetDisplayName(InFlag);

    UICheckbox* checkbox = AddRow(InBody, InTab, label, 0).GetValueHost()->Add<UICheckbox>();
    checkbox->Anchor = checkbox->Pivot = Vec2(0.0f, 0.5f);
    checkbox->Bind = [weak, checkbox, InFlag] {
        ShaderGraph* current = weak.Get();
        checkbox->IsOn = current && current->IsFlagEnabled(InFlag);
    };
    checkbox->Changed = [weak, label, InFlag, tab = &InTab](bool InEnabled) {
        EditShaderGraph(*tab, weak, label, [InFlag, InEnabled](ShaderGraph& InCurrent) {
            InCurrent.SetFlagEnabled(InFlag, InEnabled);
        });
    };
}
