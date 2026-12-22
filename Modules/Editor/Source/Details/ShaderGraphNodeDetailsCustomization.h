#pragma once
#include "GraphNodeDetailsCustomization.h"
#include "Graph/ShaderGraphNode.h"
#include <functional>
#include "ShaderGraphNodeDetailsCustomization.gen.h"

class DetailsRow;
class ShaderGraph;

class ShaderGraphNodeDetailsCustomization : public GraphNodeDetailsCustomization {
public:
    ARTIFACT_CLASS();

    virtual Class GetSupportedClass() const override { return ShaderGraphNode::StaticClass(); }
    virtual bool RebuildsOnEdit(const String& InPropertyName) const override { (void)InPropertyName; return true; }
    virtual void BuildContent(UINode& InList, Object* InObject, DetailsTab& InTab) override;

    static void BuildInlineValueEditor(UINode& InHost, ShaderValueType InType, const String& InTitle,
                                       const std::function<Vec4()>& InGet, const std::function<void(const Vec4&)>& InSet);
    static float GetInlineValueWidth(ShaderValueType InType);

    static bool FindMaterialInput(const ShaderGraph& InGraph, const String& InName, ShaderValueType& OutType);

    static void AddValueRows(UINode& InParent, DetailsTab& InTab, const String& InLabel, int32_t InDepth, ShaderValueType InType,
                             const std::function<Vec4()>& InGet, const std::function<void(const Vec4&)>& InSet,
                             const std::function<void(DetailsRow&)>& InConfigureRow = nullptr);
};
