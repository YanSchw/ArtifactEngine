#pragma once
#include "ShaderGraphNode.h"
#include "ShaderGraphNodes.gen.h"

class Texture2D;

ARTIFACT_ENUM();
enum class ShaderBinaryOp : uint32_t {
    Add,
    Subtract,
    Multiply,
    Divide,
    Minimum,
    Maximum,
    Power,
    Step,
    Modulo,
    ArcTangent2
};

ARTIFACT_ENUM();
enum class ShaderUnaryOp : uint32_t {
    OneMinus,
    Saturate,
    Negate,
    Absolute,
    Floor,
    Fraction,
    Sine,
    Cosine,
    Normalize,
    Ceil,
    Round,
    Sign,
    SquareRoot,
    Exponential,
    Logarithm,
    Tangent,
    ArcSine,
    ArcCosine,
    Reciprocal
};

ARTIFACT_ENUM();
enum class ShaderVertexInput : uint32_t {
    UV,
    VertexColor,
    WorldPosition,
    Time,
    Normal,
    ViewDirection,
    CameraPosition,
    ObjectPosition,
    ShadingMask
};

ARTIFACT_ENUM();
enum class ShaderCompareOp : uint32_t {
    Greater,
    GreaterOrEqual,
    Less,
    LessOrEqual,
    Equal,
    NotEqual
};

ARTIFACT_ENUM();
enum class ShaderBitwiseOp : uint32_t {
    And,
    Or,
    Xor,
    Not,
    ShiftLeft,
    ShiftRight,
    HasAllBits,
    HasAnyBits
};

ARTIFACT_ENUM();
enum class ShaderLogicOp : uint32_t {
    And,
    Or,
    Xor,
    Not
};

ARTIFACT_ENUM();
enum class ShaderNoiseType : uint32_t {
    Value,
    Gradient,
    Voronoi
};

/** A value the graph feeds in: a literal, or a Texture2D asset. Marking it an input publishes it
 *  under a name so material instances can override it. */
class ShaderGraphValueNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    PROPERTY()
    ShaderValueType ValueType = ShaderValueType::Float;

    PROPERTY()
    Vec4 Value = Vec4(1.0f);

    PROPERTY()
    WeakObjectPtr<Texture2D> Texture;

    PROPERTY()
    bool ExposeAsInput = false;

    PROPERTY()
    String InputName;

    bool IsTexture() const { return ValueType == ShaderValueType::Texture2D; }
    bool IsInput() const { return ExposeAsInput && !InputName.empty(); }
    String GetSamplerName() const;

    virtual void ConstructPins() override;
    virtual void SyncPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override;
    virtual String GetCategory() const override { return "Constants"; }
};

class ShaderGraphBinaryNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    PROPERTY()
    ShaderBinaryOp Operation = ShaderBinaryOp::Add;

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override;
    virtual String GetCategory() const override { return "Math"; }
};

class ShaderGraphUnaryNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    PROPERTY()
    ShaderUnaryOp Operation = ShaderUnaryOp::OneMinus;

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override;
    virtual String GetCategory() const override { return "Math"; }
};

class ShaderGraphLerpNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Lerp"; }
    virtual String GetCategory() const override { return "Math"; }
};

class ShaderGraphDotNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Dot"; }
    virtual String GetCategory() const override { return "Math"; }
};

class ShaderGraphInputNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    PROPERTY()
    ShaderVertexInput Input = ShaderVertexInput::UV;

    virtual void ConstructPins() override;
    virtual void SyncPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override;
    virtual String GetCategory() const override { return "Input"; }
};

class ShaderGraphCombineNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Combine"; }
    virtual String GetCategory() const override { return "Vector"; }
};

class ShaderGraphSplitNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Split"; }
    virtual String GetCategory() const override { return "Vector"; }
};

class ShaderGraphClampNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Clamp"; }
    virtual String GetCategory() const override { return "Math"; }
};

class ShaderGraphSmoothStepNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "SmoothStep"; }
    virtual String GetCategory() const override { return "Math"; }
};

class ShaderGraphRemapNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Remap"; }
    virtual String GetCategory() const override { return "Math"; }
    virtual String GetDescription() const override { return "Maps Input from the In range onto the Out range."; }
};

class ShaderGraphCompareNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    PROPERTY()
    ShaderCompareOp Operation = ShaderCompareOp::Greater;

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override;
    virtual String GetCategory() const override { return "Logic"; }
    virtual String GetDescription() const override { return "Picks True or False by comparing A with B."; }
};

class ShaderGraphLogicNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    PROPERTY()
    ShaderLogicOp Operation = ShaderLogicOp::And;

    virtual void ConstructPins() override;
    virtual void SyncPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override;
    virtual String GetCategory() const override { return "Logic"; }
};

class ShaderGraphSelectNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Select"; }
    virtual String GetCategory() const override { return "Logic"; }
    virtual String GetDescription() const override { return "True when Condition holds, otherwise False."; }
};

class ShaderGraphPackByteNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Pack Byte"; }
    virtual String GetCategory() const override { return "Bitwise"; }
    virtual String GetDescription() const override { return "Builds a byte from eight bits, Bit0 being the lowest."; }
};

class ShaderGraphUnpackByteNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Unpack Byte"; }
    virtual String GetCategory() const override { return "Bitwise"; }
    virtual String GetDescription() const override { return "Splits the low eight bits into bools, Bit0 being the lowest."; }
};

class ShaderGraphBitwiseNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    PROPERTY()
    ShaderBitwiseOp Operation = ShaderBitwiseOp::And;

    virtual void ConstructPins() override;
    virtual void SyncPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override;
    virtual String GetCategory() const override { return "Bitwise"; }
    virtual String GetDescription() const override;
};

class ShaderGraphLengthNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Length"; }
    virtual String GetCategory() const override { return "Vector"; }
};

class ShaderGraphDistanceNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Distance"; }
    virtual String GetCategory() const override { return "Vector"; }
};

class ShaderGraphCrossNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Cross"; }
    virtual String GetCategory() const override { return "Vector"; }
};

class ShaderGraphSwizzleNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    /** Up to four of x, y, z, w (or r, g, b, a), e.g. "zyx". */
    PROPERTY()
    String Mask = "xy";

    virtual void ConstructPins() override;
    virtual void SyncPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override;
    virtual String GetCategory() const override { return "Vector"; }
    virtual String GetDescription() const override { return "Reorders or picks components, e.g. \"zyx\"."; }

private:
    String GetValidMask() const;
};

class ShaderGraphPannerNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Panner"; }
    virtual String GetCategory() const override { return "UV"; }
    virtual String GetDescription() const override { return "Scrolls UV by Speed over Time."; }
};

class ShaderGraphTilingOffsetNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Tiling And Offset"; }
    virtual String GetCategory() const override { return "UV"; }
};

class ShaderGraphRotatorNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Rotator"; }
    virtual String GetCategory() const override { return "UV"; }
    virtual String GetDescription() const override { return "Rotates UV around Center by Angle radians."; }
};

class ShaderGraphNoiseNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    PROPERTY()
    ShaderNoiseType Type = ShaderNoiseType::Gradient;

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override;
    virtual String GetCategory() const override { return "Procedural"; }
};

class ShaderGraphCheckerboardNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Checkerboard"; }
    virtual String GetCategory() const override { return "Procedural"; }
};

class ShaderGraphFresnelNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Fresnel"; }
    virtual String GetImplicitInput(const GraphPin& InPin) const override { return InPin.Name == "Normal" ? InPin.Name : String(); }
    virtual String GetCategory() const override { return "Surface"; }
    virtual String GetDescription() const override { return "Rises towards 1 where the surface turns away from the camera."; }
};

class ShaderGraphDesaturateNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual void ConstructPins() override;
    virtual String Emit(const GraphPin& InOutputPin, ShaderGraphContext& InContext) const override;
    virtual String GetTitle() const override { return "Desaturate"; }
    virtual String GetCategory() const override { return "Color"; }
};

class ShaderGraphOutputNode : public ShaderGraphNode {
public:
    ARTIFACT_CLASS();

    virtual String GetTitle() const override { return "Output"; }
    virtual String GetPinValueText(const GraphPin& InPin) const override { (void)InPin; return String(); }
    virtual String GetCategory() const override { return "Output"; }
    virtual bool IsUserCreatable() const override { return false; }

    void SyncPropertyPins(const Array<ShaderGraphProperty>& InProperties);
};
