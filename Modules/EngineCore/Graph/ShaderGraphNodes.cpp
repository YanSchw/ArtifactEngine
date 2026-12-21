#include "ShaderGraphNodes.h"

#include "Assets/Texture2D.h"

#include <cctype>
#include <format>

static String ReadShaderInputOr(ShaderGraphContext& InContext, const GraphNode& InNode, const String& InPinName,
                                ShaderValueType InType, const String& InFallback) {
    return InContext.HasInput(InNode, InPinName) ? InContext.ReadInput(InNode, InPinName, InType) : InFallback;
}

String ShaderGraphValueNode::GetSamplerName() const {
    return std::format("sg_Texture{0}", NodeId);
}

void ShaderGraphValueNode::ConstructPins() {
    SyncPins();
}

void ShaderGraphValueNode::SyncPins() {
    const bool isTexture = IsTexture();
    const bool matches = isTexture
        ? FindPin("RGBA", GraphPinDirection::Output) != nullptr
        : FindPin("Value", GraphPinDirection::Output) != nullptr;

    if (matches) {
        if (!isTexture) {
            FindPin("Value", GraphPinDirection::Output)->TypeName = ShaderValue::GetGlslType(ValueType);
        }
        return;
    }

    Pins.Clear();
    if (isTexture) {
        AddInput("UV", "vec2");
        AddOutput("RGBA", "vec4");
        AddOutput("R", "float");
        AddOutput("G", "float");
        AddOutput("B", "float");
        AddOutput("A", "float");
    } else {
        AddOutput("Value", ShaderValue::GetGlslType(ValueType));
    }
}

String ShaderGraphValueNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    if (!IsTexture()) {
        (void)InOutputPin;
        return IsInput() ? "Material." + InputName : ShaderValue::Literal(Value, ValueType);
    }

    if (!Texture.Get()) {
        InContext.AddError(std::format("texture node '{0}' has no texture assigned", GetTitle()));
        return InOutputPin.Name == "RGBA" ? "vec4(0.0)" : "0.0";
    }

    const String uv = InContext.HasInput(*this, "UV")
        ? InContext.ReadInput(*this, "UV", ShaderValueType::Vec2)
        : String("sg_UV");
    const String sample = std::format("sg_SampleTexture({0}, {1})", GetSamplerName(), uv);
    if (InOutputPin.Name == "RGBA") {
        return sample;
    }
    return std::format("({0}).{1}", sample, (char)std::tolower(InOutputPin.Name[0]));
}

String ShaderGraphValueNode::GetTitle() const {
    if (IsInput()) {
        return std::format("Input {0}", InputName);
    }
    if (IsTexture()) {
        Texture2D* texture = Texture.Get();
        return texture ? std::format("Texture {0}", texture->GetDisplayName()) : "Texture";
    }
    return ValueType == ShaderValueType::Color ? String("Constant (Color)")
                                                : std::format("Constant ({0})", ShaderValue::GetGlslType(ValueType));
}

void ShaderGraphBinaryNode::ConstructPins() {
    AddInput("A", "vec4");
    AddInput("B", "vec4");
    AddOutput("Result", "vec4");
}

String ShaderGraphBinaryNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;

    const String a = InContext.ReadInput(*this, "A", ShaderValueType::Vec4);
    const String b = InContext.ReadInput(*this, "B", ShaderValueType::Vec4);

    switch (Operation) {
        case ShaderBinaryOp::Add:      return std::format("({0} + {1})", a, b);
        case ShaderBinaryOp::Subtract: return std::format("({0} - {1})", a, b);
        case ShaderBinaryOp::Multiply: return std::format("({0} * {1})", a, b);
        case ShaderBinaryOp::Divide:   return std::format("({0} / max({1}, vec4(1e-6)))", a, b);
        case ShaderBinaryOp::Minimum:  return std::format("min({0}, {1})", a, b);
        case ShaderBinaryOp::Maximum:  return std::format("max({0}, {1})", a, b);
        case ShaderBinaryOp::Power:    return std::format("pow(max({0}, vec4(0.0)), {1})", a, b);
        case ShaderBinaryOp::Step:     return std::format("step({0}, {1})", a, b);
        case ShaderBinaryOp::Modulo:   return std::format("mod({0}, {1})", a, b);
        case ShaderBinaryOp::ArcTangent2: return std::format("atan({0}, {1})", a, b);
    }
    return a;
}

String ShaderGraphBinaryNode::GetTitle() const {
    return EShaderBinaryOp::ConvertEnumToString(Operation);
}

void ShaderGraphUnaryNode::ConstructPins() {
    AddInput("Input", "vec4");
    AddOutput("Result", "vec4");
}

String ShaderGraphUnaryNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;

    const String value = InContext.ReadInput(*this, "Input", ShaderValueType::Vec4);

    switch (Operation) {
        case ShaderUnaryOp::OneMinus:  return std::format("(vec4(1.0) - {0})", value);
        case ShaderUnaryOp::Saturate:  return std::format("clamp({0}, vec4(0.0), vec4(1.0))", value);
        case ShaderUnaryOp::Negate:    return std::format("(-{0})", value);
        case ShaderUnaryOp::Absolute:  return std::format("abs({0})", value);
        case ShaderUnaryOp::Floor:     return std::format("floor({0})", value);
        case ShaderUnaryOp::Fraction:  return std::format("fract({0})", value);
        case ShaderUnaryOp::Sine:      return std::format("sin({0})", value);
        case ShaderUnaryOp::Cosine:    return std::format("cos({0})", value);
        case ShaderUnaryOp::Normalize: return std::format("vec4(normalize(({0}).xyz), ({0}).w)", value);
        case ShaderUnaryOp::Ceil:        return std::format("ceil({0})", value);
        case ShaderUnaryOp::Round:       return std::format("round({0})", value);
        case ShaderUnaryOp::Sign:        return std::format("sign({0})", value);
        case ShaderUnaryOp::SquareRoot:  return std::format("sqrt(max({0}, vec4(0.0)))", value);
        case ShaderUnaryOp::Exponential: return std::format("exp({0})", value);
        case ShaderUnaryOp::Logarithm:   return std::format("log(max({0}, vec4(1e-6)))", value);
        case ShaderUnaryOp::Tangent:     return std::format("tan({0})", value);
        case ShaderUnaryOp::ArcSine:     return std::format("asin(clamp({0}, vec4(-1.0), vec4(1.0)))", value);
        case ShaderUnaryOp::ArcCosine:   return std::format("acos(clamp({0}, vec4(-1.0), vec4(1.0)))", value);
        case ShaderUnaryOp::Reciprocal:  return std::format("(vec4(1.0) / {0})", value);
    }
    return value;
}

String ShaderGraphUnaryNode::GetTitle() const {
    return EShaderUnaryOp::ConvertEnumToString(Operation);
}

void ShaderGraphLerpNode::ConstructPins() {
    AddInput("A", "vec4");
    AddInput("B", "vec4");
    AddInput("Alpha", "float")->DefaultValue = Vec4(0.5f);
    AddOutput("Result", "vec4");
}

String ShaderGraphLerpNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;

    const String a = InContext.ReadInput(*this, "A", ShaderValueType::Vec4);
    const String b = InContext.ReadInput(*this, "B", ShaderValueType::Vec4);
    const String alpha = InContext.ReadInput(*this, "Alpha", ShaderValueType::Float);
    return std::format("mix({0}, {1}, {2})", a, b, alpha);
}

void ShaderGraphDotNode::ConstructPins() {
    AddInput("A", "vec3");
    AddInput("B", "vec3");
    AddOutput("Result", "float");
}

String ShaderGraphDotNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;

    const String a = InContext.ReadInput(*this, "A", ShaderValueType::Vec3);
    const String b = InContext.ReadInput(*this, "B", ShaderValueType::Vec3);
    return std::format("dot({0}, {1})", a, b);
}

void ShaderGraphInputNode::ConstructPins() {
    AddOutput("Value", "vec4");
    SyncPins();
}

static const char* VertexInputType(ShaderVertexInput InInput) {
    switch (InInput) {
        case ShaderVertexInput::UV:            return "vec2";
        case ShaderVertexInput::VertexColor:   return "vec4";
        case ShaderVertexInput::WorldPosition: return "vec3";
        case ShaderVertexInput::Time:          return "float";
        case ShaderVertexInput::Normal:
        case ShaderVertexInput::ViewDirection:
        case ShaderVertexInput::CameraPosition:
        case ShaderVertexInput::ObjectPosition: return "vec3";
        case ShaderVertexInput::ShadingMask:    return "uint";
    }
    return "vec4";
}

void ShaderGraphInputNode::SyncPins() {
    if (GraphPin* pin = FindPin("Value", GraphPinDirection::Output)) {
        pin->TypeName = VertexInputType(Input);
    }
}

String ShaderGraphInputNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    (void)InContext;

    switch (Input) {
        case ShaderVertexInput::UV:            return "sg_UV";
        case ShaderVertexInput::VertexColor:   return "sg_VertexColor";
        case ShaderVertexInput::WorldPosition: return "sg_WorldPosition";
        case ShaderVertexInput::Time:          return "sg_Time";
        case ShaderVertexInput::Normal:         return "sg_Normal";
        case ShaderVertexInput::ViewDirection:  return "normalize(u_CameraPosition.xyz - sg_WorldPosition)";
        case ShaderVertexInput::CameraPosition: return "u_CameraPosition.xyz";
        case ShaderVertexInput::ObjectPosition: return "u_ShaderData.WorldTransform[3].xyz";
        case ShaderVertexInput::ShadingMask:    return "sg_ShadingMask";
    }
    return "vec4(0.0)";
}

String ShaderGraphInputNode::GetTitle() const {
    return EShaderVertexInput::ConvertEnumToString(Input);
}

void ShaderGraphCombineNode::ConstructPins() {
    AddInput("X", "float");
    AddInput("Y", "float");
    AddInput("Z", "float");
    AddInput("W", "float")->DefaultValue = Vec4(1.0f);
    AddOutput("Result", "vec4");
}

String ShaderGraphCombineNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;

    return std::format("vec4({0}, {1}, {2}, {3})",
                       InContext.ReadInput(*this, "X", ShaderValueType::Float),
                       InContext.ReadInput(*this, "Y", ShaderValueType::Float),
                       InContext.ReadInput(*this, "Z", ShaderValueType::Float),
                       InContext.ReadInput(*this, "W", ShaderValueType::Float));
}

void ShaderGraphSplitNode::ConstructPins() {
    AddInput("Input", "vec4");
    AddOutput("X", "float");
    AddOutput("Y", "float");
    AddOutput("Z", "float");
    AddOutput("W", "float");
}

String ShaderGraphSplitNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    const String value = InContext.ReadInput(*this, "Input", ShaderValueType::Vec4);
    return std::format("({0}).{1}", value, (char)std::tolower(InOutputPin.Name[0]));
}

void ShaderGraphClampNode::ConstructPins() {
    AddInput("Input", "vec4");
    AddInput("Min", "vec4")->DefaultValue = Vec4(0.0f);
    AddInput("Max", "vec4")->DefaultValue = Vec4(1.0f);
    AddOutput("Result", "vec4");
}

String ShaderGraphClampNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    return std::format("clamp({0}, {1}, {2})", InContext.ReadInput(*this, "Input", ShaderValueType::Vec4),
                       InContext.ReadInput(*this, "Min", ShaderValueType::Vec4), InContext.ReadInput(*this, "Max", ShaderValueType::Vec4));
}

void ShaderGraphSmoothStepNode::ConstructPins() {
    AddInput("Edge0", "vec4")->DefaultValue = Vec4(0.0f);
    AddInput("Edge1", "vec4")->DefaultValue = Vec4(1.0f);
    AddInput("Input", "vec4");
    AddOutput("Result", "vec4");
}

String ShaderGraphSmoothStepNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    return std::format("smoothstep({0}, {1}, {2})", InContext.ReadInput(*this, "Edge0", ShaderValueType::Vec4),
                       InContext.ReadInput(*this, "Edge1", ShaderValueType::Vec4), InContext.ReadInput(*this, "Input", ShaderValueType::Vec4));
}

void ShaderGraphRemapNode::ConstructPins() {
    AddInput("Input", "vec4");
    AddInput("InMin", "vec4")->DefaultValue = Vec4(0.0f);
    AddInput("InMax", "vec4")->DefaultValue = Vec4(1.0f);
    AddInput("OutMin", "vec4")->DefaultValue = Vec4(0.0f);
    AddInput("OutMax", "vec4")->DefaultValue = Vec4(1.0f);
    AddOutput("Result", "vec4");
}

String ShaderGraphRemapNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    const String inMin = InContext.Hoist(InContext.ReadInput(*this, "InMin", ShaderValueType::Vec4), ShaderValueType::Vec4);
    const String outMin = InContext.Hoist(InContext.ReadInput(*this, "OutMin", ShaderValueType::Vec4), ShaderValueType::Vec4);
    return std::format("({0} + ({1} - {2}) * ({3} - {0}) / ({4} - {2}))", outMin,
                       InContext.ReadInput(*this, "Input", ShaderValueType::Vec4), inMin,
                       InContext.ReadInput(*this, "OutMax", ShaderValueType::Vec4), InContext.ReadInput(*this, "InMax", ShaderValueType::Vec4));
}

void ShaderGraphCompareNode::ConstructPins() {
    AddInput("A", "float");
    AddInput("B", "float");
    AddInput("True", "vec4")->DefaultValue = Vec4(1.0f);
    AddInput("False", "vec4")->DefaultValue = Vec4(0.0f);
    AddOutput("Result", "vec4");
}

static const char* CompareOperator(ShaderCompareOp InOperation) {
    switch (InOperation) {
        case ShaderCompareOp::Greater:        return ">";
        case ShaderCompareOp::GreaterOrEqual: return ">=";
        case ShaderCompareOp::Less:           return "<";
        case ShaderCompareOp::LessOrEqual:    return "<=";
        case ShaderCompareOp::Equal:          return "==";
        case ShaderCompareOp::NotEqual:       return "!=";
    }
    return ">";
}

String ShaderGraphCompareNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    return std::format("(({0}) {1} ({2}) ? {3} : {4})", InContext.ReadInput(*this, "A", ShaderValueType::Float),
                       CompareOperator(Operation), InContext.ReadInput(*this, "B", ShaderValueType::Float),
                       InContext.ReadInput(*this, "True", ShaderValueType::Vec4), InContext.ReadInput(*this, "False", ShaderValueType::Vec4));
}

String ShaderGraphCompareNode::GetTitle() const {
    return std::format("If A {0} B", CompareOperator(Operation));
}

void ShaderGraphBitwiseNode::ConstructPins() {
    AddInput("A", "uint");
    AddOutput("Result", "uint");
    SyncPins();
}

void ShaderGraphBitwiseNode::SyncPins() {
    const bool wantsB = Operation != ShaderBitwiseOp::Not;
    if (wantsB && !FindPin("B", GraphPinDirection::Input)) {
        AddInput("B", "uint")->DefaultValue = Vec4(1.0f);
    } else if (!wantsB) {
        Pins.Filter([](const SharedObjectPtr<GraphPin>& InPin) { return InPin->Name != "B"; });
    }
    for (const SharedObjectPtr<GraphPin>& pin : Pins) {
        pin->TypeName = "uint";
    }
    const bool test = Operation == ShaderBitwiseOp::HasAllBits || Operation == ShaderBitwiseOp::HasAnyBits;
    FindPin("Result", GraphPinDirection::Output)->TypeName = test ? "bool" : "uint";
}

String ShaderGraphBitwiseNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    const String a = InContext.ReadInput(*this, "A", ShaderValueType::UInt);
    if (Operation == ShaderBitwiseOp::Not) {
        return std::format("(~{0} & 0xFFu)", a);
    }
    const String b = InContext.ReadInput(*this, "B", ShaderValueType::UInt);
    switch (Operation) {
        case ShaderBitwiseOp::And:        return std::format("({0} & {1})", a, b);
        case ShaderBitwiseOp::Or:         return std::format("({0} | {1})", a, b);
        case ShaderBitwiseOp::Xor:        return std::format("({0} ^ {1})", a, b);
        case ShaderBitwiseOp::ShiftLeft:  return std::format("({0} << {1})", a, b);
        case ShaderBitwiseOp::ShiftRight: return std::format("({0} >> {1})", a, b);
        case ShaderBitwiseOp::HasAllBits: return std::format("(({0} & {1}) == {1})", a, b);
        case ShaderBitwiseOp::HasAnyBits: return std::format("(({0} & {1}) != 0u)", a, b);
        case ShaderBitwiseOp::Not:        break;
    }
    return "0u";
}

void ShaderGraphLogicNode::ConstructPins() {
    AddInput("A", "bool");
    AddOutput("Result", "bool");
    SyncPins();
}

void ShaderGraphLogicNode::SyncPins() {
    const bool wantsB = Operation != ShaderLogicOp::Not;
    if (wantsB && !FindPin("B", GraphPinDirection::Input)) {
        AddInput("B", "bool");
    } else if (!wantsB) {
        Pins.Filter([](const SharedObjectPtr<GraphPin>& InPin) { return InPin->Name != "B"; });
    }
}

String ShaderGraphLogicNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    const String a = InContext.ReadInput(*this, "A", ShaderValueType::Bool);
    if (Operation == ShaderLogicOp::Not) {
        return std::format("(!{0})", a);
    }
    const String b = InContext.ReadInput(*this, "B", ShaderValueType::Bool);
    switch (Operation) {
        case ShaderLogicOp::And: return std::format("({0} && {1})", a, b);
        case ShaderLogicOp::Or:  return std::format("({0} || {1})", a, b);
        case ShaderLogicOp::Xor: return std::format("({0} ^^ {1})", a, b);
        case ShaderLogicOp::Not: break;
    }
    return "false";
}

String ShaderGraphLogicNode::GetTitle() const {
    return EShaderLogicOp::ConvertEnumToString(Operation);
}

void ShaderGraphSelectNode::ConstructPins() {
    AddInput("Condition", "bool");
    AddInput("True", "vec4")->DefaultValue = Vec4(1.0f);
    AddInput("False", "vec4")->DefaultValue = Vec4(0.0f);
    AddOutput("Result", "vec4");
}

String ShaderGraphSelectNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    return std::format("({0} ? {1} : {2})", InContext.ReadInput(*this, "Condition", ShaderValueType::Bool),
                       InContext.ReadInput(*this, "True", ShaderValueType::Vec4), InContext.ReadInput(*this, "False", ShaderValueType::Vec4));
}

void ShaderGraphPackByteNode::ConstructPins() {
    for (int32_t bit = 0; bit < 8; bit++) {
        AddInput(std::format("Bit{0}", bit), "bool");
    }
    AddOutput("Byte", "uint");
}

String ShaderGraphPackByteNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    String result;
    for (int32_t bit = 0; bit < 8; bit++) {
        result += std::format("{0}(uint({1}) << {2}u)", bit == 0 ? "" : " | ",
                              InContext.ReadInput(*this, std::format("Bit{0}", bit), ShaderValueType::Bool), bit);
    }
    return "(" + result + ")";
}

void ShaderGraphUnpackByteNode::ConstructPins() {
    AddInput("Byte", "uint");
    for (int32_t bit = 0; bit < 8; bit++) {
        AddOutput(std::format("Bit{0}", bit), "bool");
    }
}

String ShaderGraphUnpackByteNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    const int32_t bit = InOutputPin.Name.size() > 3 ? InOutputPin.Name[3] - '0' : 0;
    return std::format("((({0}) >> {1}u) & 1u) != 0u", InContext.ReadInput(*this, "Byte", ShaderValueType::UInt), bit);
}

String ShaderGraphBitwiseNode::GetTitle() const {
    switch (Operation) {
        case ShaderBitwiseOp::Not:        return "Bitwise Not (8 bit)";
        case ShaderBitwiseOp::ShiftLeft:  return "Shift Left";
        case ShaderBitwiseOp::ShiftRight: return "Shift Right";
        case ShaderBitwiseOp::HasAllBits: return "Has All Bits";
        case ShaderBitwiseOp::HasAnyBits: return "Has Any Bits";
        default: break;
    }
    return "Bitwise " + EShaderBitwiseOp::ConvertEnumToString(Operation);
}

String ShaderGraphBitwiseNode::GetDescription() const {
    switch (Operation) {
        case ShaderBitwiseOp::HasAllBits: return "True when A contains every bit of B.";
        case ShaderBitwiseOp::HasAnyBits: return "True when A and B share a bit.";
        default: break;
    }
    return "Combines the bits of A and B.";
}

void ShaderGraphLengthNode::ConstructPins() {
    AddInput("Input", "vec3");
    AddOutput("Result", "float");
}

String ShaderGraphLengthNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    return std::format("length({0})", InContext.ReadInput(*this, "Input", ShaderValueType::Vec3));
}

void ShaderGraphDistanceNode::ConstructPins() {
    AddInput("A", "vec3");
    AddInput("B", "vec3");
    AddOutput("Result", "float");
}

String ShaderGraphDistanceNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    return std::format("distance({0}, {1})", InContext.ReadInput(*this, "A", ShaderValueType::Vec3),
                       InContext.ReadInput(*this, "B", ShaderValueType::Vec3));
}

void ShaderGraphCrossNode::ConstructPins() {
    AddInput("A", "vec3");
    AddInput("B", "vec3");
    AddOutput("Result", "vec3");
}

String ShaderGraphCrossNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    return std::format("cross({0}, {1})", InContext.ReadInput(*this, "A", ShaderValueType::Vec3),
                       InContext.ReadInput(*this, "B", ShaderValueType::Vec3));
}

String ShaderGraphSwizzleNode::GetValidMask() const {
    String mask;
    for (char c : Mask) {
        const char lower = (char)std::tolower((unsigned char)c);
        const size_t index = String("rgba").find(lower);
        const char component = index != String::npos ? "xyzw"[index] : lower;
        if (String("xyzw").find(component) != String::npos && mask.size() < 4) {
            mask += component;
        }
    }
    return mask.empty() ? String("x") : mask;
}

void ShaderGraphSwizzleNode::ConstructPins() {
    AddInput("Input", "vec4");
    AddOutput("Result", "vec2");
    SyncPins();
}

void ShaderGraphSwizzleNode::SyncPins() {
    static const char* s_Types[] = { "float", "vec2", "vec3", "vec4" };
    if (GraphPin* pin = FindPin("Result", GraphPinDirection::Output)) {
        pin->TypeName = s_Types[GetValidMask().size() - 1];
    }
}

String ShaderGraphSwizzleNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    return std::format("({0}).{1}", InContext.ReadInput(*this, "Input", ShaderValueType::Vec4), GetValidMask());
}

String ShaderGraphSwizzleNode::GetTitle() const {
    return std::format("Swizzle .{0}", GetValidMask());
}

void ShaderGraphPannerNode::ConstructPins() {
    AddInput("UV", "vec2");
    AddInput("Speed", "vec2")->DefaultValue = Vec4(0.1f, 0.0f, 0.0f, 0.0f);
    AddInput("Time", "float");
    AddOutput("Result", "vec2");
}

String ShaderGraphPannerNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    return std::format("({0} + {1} * {2})", ReadShaderInputOr(InContext, *this, "UV", ShaderValueType::Vec2, "sg_UV"),
                       InContext.ReadInput(*this, "Speed", ShaderValueType::Vec2),
                       ReadShaderInputOr(InContext, *this, "Time", ShaderValueType::Float, "sg_Time"));
}

void ShaderGraphTilingOffsetNode::ConstructPins() {
    AddInput("UV", "vec2");
    AddInput("Tiling", "vec2")->DefaultValue = Vec4(1.0f);
    AddInput("Offset", "vec2")->DefaultValue = Vec4(0.0f);
    AddOutput("Result", "vec2");
}

String ShaderGraphTilingOffsetNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    return std::format("({0} * {1} + {2})", ReadShaderInputOr(InContext, *this, "UV", ShaderValueType::Vec2, "sg_UV"),
                       InContext.ReadInput(*this, "Tiling", ShaderValueType::Vec2), InContext.ReadInput(*this, "Offset", ShaderValueType::Vec2));
}

void ShaderGraphRotatorNode::ConstructPins() {
    AddInput("UV", "vec2");
    AddInput("Center", "vec2")->DefaultValue = Vec4(0.5f);
    AddInput("Angle", "float")->DefaultValue = Vec4(0.0f);
    AddOutput("Result", "vec2");
}

String ShaderGraphRotatorNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    const String center = InContext.Hoist(InContext.ReadInput(*this, "Center", ShaderValueType::Vec2), ShaderValueType::Vec2);
    const String angle = InContext.Hoist(InContext.ReadInput(*this, "Angle", ShaderValueType::Float), ShaderValueType::Float);
    const String uv = ReadShaderInputOr(InContext, *this, "UV", ShaderValueType::Vec2, "sg_UV");
    return std::format("({0} + mat2(cos({1}), sin({1}), -sin({1}), cos({1})) * ({2} - {0}))", center, angle, uv);
}

void ShaderGraphNoiseNode::ConstructPins() {
    AddInput("UV", "vec2");
    AddInput("Scale", "float")->DefaultValue = Vec4(10.0f);
    AddOutput("Result", "float");
}

String ShaderGraphNoiseNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    static const char* s_Functions[] = { "sg_ValueNoise", "sg_GradientNoise", "sg_VoronoiNoise" };
    return std::format("{0}({1} * {2})", s_Functions[(uint32_t)Type],
                       ReadShaderInputOr(InContext, *this, "UV", ShaderValueType::Vec2, "sg_UV"),
                       InContext.ReadInput(*this, "Scale", ShaderValueType::Float));
}

String ShaderGraphNoiseNode::GetTitle() const {
    return std::format("{0} Noise", EShaderNoiseType::ConvertEnumToString(Type));
}

void ShaderGraphCheckerboardNode::ConstructPins() {
    AddInput("UV", "vec2");
    AddInput("Frequency", "vec2")->DefaultValue = Vec4(8.0f);
    AddInput("ColorA", "vec4")->DefaultValue = Vec4(0.2f, 0.2f, 0.2f, 1.0f);
    AddInput("ColorB", "vec4")->DefaultValue = Vec4(0.8f, 0.8f, 0.8f, 1.0f);
    AddOutput("Result", "vec4");
}

String ShaderGraphCheckerboardNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    const String cell = InContext.Hoist(std::format("floor({0} * {1})",
        ReadShaderInputOr(InContext, *this, "UV", ShaderValueType::Vec2, "sg_UV"),
        InContext.ReadInput(*this, "Frequency", ShaderValueType::Vec2)), ShaderValueType::Vec2);
    return std::format("mix({0}, {1}, mod({2}.x + {2}.y, 2.0))", InContext.ReadInput(*this, "ColorA", ShaderValueType::Vec4),
                       InContext.ReadInput(*this, "ColorB", ShaderValueType::Vec4), cell);
}

void ShaderGraphFresnelNode::ConstructPins() {
    AddInput("Normal", "vec3");
    AddInput("Power", "float")->DefaultValue = Vec4(5.0f);
    AddOutput("Result", "float");
}

String ShaderGraphFresnelNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    return std::format("pow(1.0 - clamp(dot(normalize({0}), normalize(u_CameraPosition.xyz - sg_WorldPosition)), 0.0, 1.0), {1})",
                       ReadShaderInputOr(InContext, *this, "Normal", ShaderValueType::Vec3, "sg_Normal"),
                       InContext.ReadInput(*this, "Power", ShaderValueType::Float));
}

void ShaderGraphDesaturateNode::ConstructPins() {
    AddInput("Color", "vec4");
    AddInput("Fraction", "float")->DefaultValue = Vec4(1.0f);
    AddOutput("Result", "vec4");
}

String ShaderGraphDesaturateNode::Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const {
    (void)InOutputPin;
    const String color = InContext.Hoist(InContext.ReadInput(*this, "Color", ShaderValueType::Vec4), ShaderValueType::Vec4);
    return std::format("vec4(mix({0}.rgb, vec3(dot({0}.rgb, vec3(0.2126, 0.7152, 0.0722))), {1}), {0}.a)", color,
                       InContext.ReadInput(*this, "Fraction", ShaderValueType::Float));
}

void ShaderGraphOutputNode::SyncPropertyPins(const Array<ShaderGraphProperty>& InProperties) {
    Array<SharedObjectPtr<GraphPin>> kept;

    for (const ShaderGraphProperty& property : InProperties) {
        GraphPin* existing = FindPin(property.Name, GraphPinDirection::Input);
        if (existing) {
            existing->TypeName = ShaderValue::GetGlslType(property.Type);
            for (const SharedObjectPtr<GraphPin>& pin : Pins) {
                if (pin.Get() == existing) {
                    kept.Add(pin);
                    break;
                }
            }
            continue;
        }

        GraphPin* pin = Object::Create<GraphPin>();
        pin->Name = property.Name;
        pin->TypeName = ShaderValue::GetGlslType(property.Type);
        pin->Direction = GraphPinDirection::Input;
        pin->DefaultValue = property.DefaultValue;
        kept.Add(SharedObjectPtr<GraphPin>(pin));
    }

    Pins = kept;
}
