#include "ShaderGraphTypes.h"
#include "RHI/Vertex.h"

#include <cctype>
#include <format>

bool ShaderGraphFlags::Parse(const String& InText, ShaderGraphFlag& OutFlag) {
    for (ShaderGraphFlag flag : EShaderGraphFlag::GetValues()) {
        if (GetName(flag) == InText) {
            OutFlag = flag;
            return true;
        }
    }
    return false;
}

String ShaderGraphFlags::GetName(ShaderGraphFlag InFlag) {
    return EShaderGraphFlag::ConvertEnumToString(InFlag);
}

String ShaderGraphFlags::GetDisplayName(ShaderGraphFlag InFlag) {
    String result;
    for (char c : GetName(InFlag)) {
        if (std::isupper((unsigned char)c) && !result.empty()) {
            result += ' ';
        }
        result += c;
    }
    return result;
}

String ShaderGraphFlags::GetDefine(ShaderGraphFlag InFlag) {
    String result = "SG";
    for (char c : GetName(InFlag)) {
        if (std::isupper((unsigned char)c)) {
            result += '_';
        }
        result += (char)std::toupper((unsigned char)c);
    }
    return result;
}

Array<ShaderDataType> ShaderGraphFlags::GetVertexLayout(ShaderGraphFlag InFlag) {
    return InFlag == ShaderGraphFlag::SkeletalSurface ? SkeletalVertex::GetLayout() : Vertex::GetLayout();
}

String ShaderValue::GetGlslType(ShaderValueType InType) {
    switch (InType) {
        case ShaderValueType::Float: return "float";
        case ShaderValueType::Vec2:  return "vec2";
        case ShaderValueType::Vec3:  return "vec3";
        case ShaderValueType::Vec4:  return "vec4";
        case ShaderValueType::Color: return "vec4";
        case ShaderValueType::Texture2D: return "sampler2D";
        case ShaderValueType::Bool:  return "bool";
        case ShaderValueType::Int:   return "int";
        case ShaderValueType::UInt:  return "uint";
    }
    return "float";
}

bool ShaderValue::ParseGlslType(const String& InText, ShaderValueType& OutType) {
    if (InText == "float") { OutType = ShaderValueType::Float; return true; }
    if (InText == "vec2")  { OutType = ShaderValueType::Vec2; return true; }
    if (InText == "vec3")  { OutType = ShaderValueType::Vec3; return true; }
    if (InText == "vec4")  { OutType = ShaderValueType::Vec4; return true; }
    if (InText == "Color") { OutType = ShaderValueType::Color; return true; }
    if (InText == "sampler2D" || InText == "Texture2D") { OutType = ShaderValueType::Texture2D; return true; }
    if (InText == "bool")  { OutType = ShaderValueType::Bool; return true; }
    if (InText == "int")   { OutType = ShaderValueType::Int; return true; }
    if (InText == "uint")  { OutType = ShaderValueType::UInt; return true; }
    return false;
}

uint32_t ShaderValue::GetComponentCount(ShaderValueType InType) {
    switch (InType) {
        case ShaderValueType::Float: return 1;
        case ShaderValueType::Vec2:  return 2;
        case ShaderValueType::Vec3:  return 3;
        case ShaderValueType::Vec4:  return 4;
        case ShaderValueType::Color: return 4;
        case ShaderValueType::Texture2D: return 0;
        case ShaderValueType::Bool:
        case ShaderValueType::Int:
        case ShaderValueType::UInt:  return 1;
    }
    return 1;
}

bool ShaderValue::IsFloatBased(ShaderValueType InType) {
    return InType != ShaderValueType::Bool && InType != ShaderValueType::Int && InType != ShaderValueType::UInt;
}

void ShaderValue::WriteToBlock(const Vec4& InValue, ShaderValueType InType, byte* OutBlock) {
    if (IsFloatBased(InType)) {
        const Vec4 value = InType == ShaderValueType::Color ? ColorSpace::ToLinear(InValue) : InValue;
        memcpy(OutBlock, &value, GetSize(InType));
        return;
    }
    const float value = glm::round(InValue.x);
    const int32_t bits = InType == ShaderValueType::Bool ? (InValue.x != 0.0f ? 1 : 0)
                       : InType == ShaderValueType::UInt ? (int32_t)(uint32_t)glm::max(value, 0.0f)
                       : (int32_t)value;
    memcpy(OutBlock, &bits, sizeof(bits));
}

uint32_t ShaderValue::GetAlignment(ShaderValueType InType) {
    const uint32_t components = GetComponentCount(InType);
    return components == 1 ? 4 : (components == 2 ? 8 : 16);
}

uint32_t ShaderValue::GetSize(ShaderValueType InType) {
    return GetComponentCount(InType) * 4;
}

String ShaderValue::Convert(const String& InExpression, ShaderValueType InFrom, ShaderValueType InTo) {
    if (InFrom == InTo || InFrom == ShaderValueType::Texture2D || InTo == ShaderValueType::Texture2D) {
        return InExpression;
    }

    const uint32_t from = GetComponentCount(InFrom);
    const uint32_t to = GetComponentCount(InTo);

    if (!IsFloatBased(InFrom) || !IsFloatBased(InTo)) {
        const String scalar = from > 1 ? std::format("({0}).x", InExpression) : InExpression;
        switch (InTo) {
            case ShaderValueType::Bool: return std::format("bool({0})", scalar);
            case ShaderValueType::Int:  return std::format("int({0})", scalar);
            case ShaderValueType::UInt:
                if (InFrom == ShaderValueType::Int) {
                    return std::format("uint(max({0}, 0))", scalar);
                }
                return IsFloatBased(InFrom) ? std::format("uint(max({0}, 0.0))", scalar) : std::format("uint({0})", scalar);
            case ShaderValueType::Float: return std::format("float({0})", scalar);
            default:
                return std::format("{0}(float({1}))", GetGlslType(InTo), scalar);
        }
    }

    if (from == 1) {
        return std::format("{0}({1})", GetGlslType(InTo), InExpression);
    }
    if (from > to) {
        static const char* s_Swizzle[] = { "", "x", "xy", "xyz", "xyzw" };
        return std::format("({0}).{1}", InExpression, s_Swizzle[to]);
    }

    String padding;
    for (uint32_t i = from; i < to; i++) {
        padding += i == 3 ? ", 1.0" : ", 0.0";
    }
    return std::format("{0}({1}{2})", GetGlslType(InTo), InExpression, padding);
}

String ShaderValue::Literal(const Vec4& InValue, ShaderValueType InType) {
    switch (InType) {
        case ShaderValueType::Float: return std::format("{:#.6}", InValue.x);
        case ShaderValueType::Vec2:  return std::format("vec2({:#.6}, {:#.6})", InValue.x, InValue.y);
        case ShaderValueType::Vec3:  return std::format("vec3({:#.6}, {:#.6}, {:#.6})", InValue.x, InValue.y, InValue.z);
        case ShaderValueType::Vec4:  return std::format("vec4({:#.6}, {:#.6}, {:#.6}, {:#.6})", InValue.x, InValue.y, InValue.z, InValue.w);
        case ShaderValueType::Color: return Literal(ColorSpace::ToLinear(InValue), ShaderValueType::Vec4);
        case ShaderValueType::Bool:  return InValue.x != 0.0f ? "true" : "false";
        case ShaderValueType::Int:   return std::format("{}", (int32_t)glm::round(InValue.x));
        case ShaderValueType::UInt:  return std::format("{}u", (uint32_t)glm::max(glm::round(InValue.x), 0.0f));
        default: break;
    }
    return "0.0";
}
