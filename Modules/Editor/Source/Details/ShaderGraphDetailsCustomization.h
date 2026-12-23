#pragma once
#include "DetailsCustomization.h"
#include "Assets/ShaderGraph.h"
#include "ShaderGraphDetailsCustomization.gen.h"

class ShaderGraphDetailsCustomization : public DetailsCustomization {
public:
    ARTIFACT_CLASS();

    virtual Class GetSupportedClass() const override { return ShaderGraph::StaticClass(); }
    virtual void BuildContent(UINode& InList, Object* InObject, DetailsTab& InTab) override;

private:
    static void AddTemplateRow(UINode& InBody, DetailsTab& InTab, ShaderGraph& InGraph, const String& InLabel,
                               String ShaderTemplateInfo::* InField,
                               const std::function<Array<ShaderTemplateInfo>(const ShaderTemplateInfo&)>& InFindTemplates);
    static void AddStateRow(UINode& InBody, DetailsTab& InTab, ShaderGraph& InGraph, const String& InState);
    static void AddFlagRow(UINode& InBody, DetailsTab& InTab, ShaderGraph& InGraph, ShaderGraphFlag InFlag);
};
