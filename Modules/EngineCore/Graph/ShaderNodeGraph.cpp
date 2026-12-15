#include "ShaderNodeGraph.h"

#include "Graph/ShaderGraphNode.h"
#include "Graph/ShaderGraphNodes.h"

bool ShaderNodeGraph::ArePinTypesCompatible(const String& InOutputType, const String& InInputType) const {
    ShaderValueType output = ShaderValueType::Float;
    ShaderValueType input = ShaderValueType::Float;
    return ShaderValue::ParseGlslType(InOutputType, output)
        && ShaderValue::ParseGlslType(InInputType, input);
}

bool ShaderNodeGraph::AllowsNodeClass(const Class& InNodeClass) const {
    return InNodeClass != ShaderGraphNode::StaticClass()
        && InNodeClass.IsSubclassOf(ShaderGraphNode::StaticClass());
}

template<typename TNode, typename TEnum>
static void AddShaderNodeVariants(Array<GraphNodeTemplate>& OutTemplates, const String& InEnumName, TEnum TNode::*InMember) {
    const Enum enumType(InEnumName);
    for (const Enum::EnumValue& entry : enumType.GetValues()) {
        const int64_t value = entry.Value;
        TNode* node = Object::Create<TNode>();
        node->*InMember = (TEnum)value;
        OutTemplates.Add({ node->GetCategory(), node->GetTitle(), node->GetDescription(), TNode::StaticClass(),
                           [InMember, value](GraphNode& InNode) { Cast<TNode>(&InNode)->*InMember = (TEnum)value; } });
        delete node;
    }
}

void ShaderNodeGraph::CollectNodeTemplates(Array<GraphNodeTemplate>& OutTemplates, Object* InContext) const {
    Array<GraphNodeTemplate> generic;
    NodeGraph::CollectNodeTemplates(generic, InContext);
    const Array<Class> variantClasses = { ShaderGraphBinaryNode::StaticClass(), ShaderGraphUnaryNode::StaticClass(),
                                          ShaderGraphInputNode::StaticClass(), ShaderGraphCompareNode::StaticClass(),
                                          ShaderGraphNoiseNode::StaticClass(), ShaderGraphBitwiseNode::StaticClass(),
                                          ShaderGraphLogicNode::StaticClass(), ShaderGraphValueNode::StaticClass() };
    for (const GraphNodeTemplate& entry : generic) {
        if (!variantClasses.Contains(entry.NodeClass)) {
            OutTemplates.Add(entry);
        }
    }
    AddShaderNodeVariants(OutTemplates, "ShaderBinaryOp", &ShaderGraphBinaryNode::Operation);
    AddShaderNodeVariants(OutTemplates, "ShaderUnaryOp", &ShaderGraphUnaryNode::Operation);
    AddShaderNodeVariants(OutTemplates, "ShaderVertexInput", &ShaderGraphInputNode::Input);
    AddShaderNodeVariants(OutTemplates, "ShaderCompareOp", &ShaderGraphCompareNode::Operation);
    AddShaderNodeVariants(OutTemplates, "ShaderNoiseType", &ShaderGraphNoiseNode::Type);
    AddShaderNodeVariants(OutTemplates, "ShaderBitwiseOp", &ShaderGraphBitwiseNode::Operation);
    AddShaderNodeVariants(OutTemplates, "ShaderLogicOp", &ShaderGraphLogicNode::Operation);
    AddShaderNodeVariants(OutTemplates, "ShaderValueType", &ShaderGraphValueNode::ValueType);
}
