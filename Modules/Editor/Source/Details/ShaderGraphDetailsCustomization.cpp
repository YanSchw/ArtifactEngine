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

/** One template per domain, keeping the current shading model wherever the domain offers it. */
static Array<ShaderTemplateInfo> FindShaderDomains(const ShaderTemplateInfo& InCurrent) {
    Array<ShaderTemplateInfo> domains;
    for (const ShaderTemplateInfo& info : ShaderTemplate::FindAll()) {
        int32_t index = 0;
        while (index < domains.Size() && domains[index].Domain != info.Domain) {
            index++;
        }
        if (index == domains.Size()) {
            domains.Add(info);
        } else if (info.ShadingModel == InCurrent.ShadingModel) {
            domains[index] = info;
        }
    }
    return domains;
}

static Array<ShaderTemplateInfo> FindShadingModels(const ShaderTemplateInfo& InCurrent) {
    Array<ShaderTemplateInfo> models;
    for (const ShaderTemplateInfo& info : ShaderTemplate::FindAll()) {
        if (info.Domain == InCurrent.Domain) {
            models.Add(info);
        }
    }
    return models;
}

void ShaderGraphDetailsCustomization::BuildContent(UINode& InList, Object* InObject, DetailsTab& InTab) {
    ShaderGraph* graph = Cast<ShaderGraph>(InObject);
    if (!graph) {
        return;
    }

    UINode& shader = *AddCategory(InList, InTab, "Shader", 0).GetBody();
    AddTemplateRow(shader, InTab, *graph, "Shader Domain", &ShaderTemplateInfo::Domain, FindShaderDomains);
    AddTemplateRow(shader, InTab, *graph, "Shading Model", &ShaderTemplateInfo::ShadingModel, FindShadingModels);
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

void ShaderGraphDetailsCustomization::AddTemplateRow(UINode& InBody, DetailsTab& InTab, ShaderGraph& InGraph, const String& InLabel,
                                                     String ShaderTemplateInfo::* InField,
                                                     const std::function<Array<ShaderTemplateInfo>(const ShaderTemplateInfo&)>& InFindTemplates) {
    const WeakObjectPtr<ShaderGraph> weak(&InGraph);
    const auto templates = std::make_shared<Array<ShaderTemplateInfo>>();

    UIDropdown* dropdown = AddRow(InBody, InTab, InLabel, 0).GetValueHost()->Add<UIDropdown>();
    dropdown->Fill();
    dropdown->GetOptions = [weak, templates, InField, InFindTemplates] {
        Array<UIDropdownOption> options;
        if (ShaderGraph* current = weak.Get()) {
            *templates = InFindTemplates(current->GetTemplate().GetInfo());
            for (const ShaderTemplateInfo& info : *templates) {
                options.Add(info.*InField);
            }
        }
        return options;
    };
    dropdown->GetSelectedLabel = [weak, InField] {
        ShaderGraph* current = weak.Get();
        return current ? current->GetTemplate().GetInfo().*InField : String();
    };
    dropdown->GetSelectedIndex = [weak, templates]() -> int32_t {
        ShaderGraph* current = weak.Get();
        for (int32_t i = 0; current && i < templates->Size(); i++) {
            if ((*templates)[i].Path == current->GetTemplatePath()) {
                return i;
            }
        }
        return -1;
    };
    dropdown->SelectionChanged = [weak, InLabel, templates, tab = &InTab](int32_t InIndex) {
        if (InIndex >= 0 && InIndex < templates->Size()) {
            EditShaderGraph(*tab, weak, InLabel, [&](ShaderGraph& InCurrent) { InCurrent.SetTemplatePath((*templates)[InIndex].Path); });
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
