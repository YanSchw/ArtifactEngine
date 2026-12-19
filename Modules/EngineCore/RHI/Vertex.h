#pragma once
#include "Common/Types.h"
#include "ShaderDataType.h"

struct Vertex {
    Vec3 Position;
    Vec3 Color;
    Vec2 TexCoord;
    Vec3 Normal;

    static Array<ShaderDataType> GetLayout() {
        return { ShaderDataType::Float3, ShaderDataType::Float3, ShaderDataType::Float2, ShaderDataType::Float3 };
    }
};

struct SkeletalVertex {
    static constexpr int32_t MaxInfluences = 4;

    Vec3 Position;
    Vec3 Color;
    Vec2 TexCoord;
    Vec3 Normal;
    Vec4 BoneIndices = Vec4(0.0f);
    Vec4 BoneWeights = Vec4(0.0f);

    SkeletalVertex() = default;
    explicit SkeletalVertex(const Vertex& InVertex)
        : Position(InVertex.Position), Color(InVertex.Color), TexCoord(InVertex.TexCoord), Normal(InVertex.Normal) {}

    static Array<ShaderDataType> GetLayout() {
        return { ShaderDataType::Float3, ShaderDataType::Float3, ShaderDataType::Float2, ShaderDataType::Float3,
                 ShaderDataType::Float4, ShaderDataType::Float4 };
    }
};
