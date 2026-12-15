#pragma once

#include <cstdint>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/glm.hpp>

#include "Common/String.h"

using byte = uint8_t;

using Vec2 = glm::vec2;
using Vec3 = glm::vec3;
using Vec4 = glm::vec4;
using Color = glm::vec4;
using Mat3 = glm::mat3;
using Mat4 = glm::mat4;
using Quat = glm::quat;

namespace ColorSpace {
    inline float SrgbToLinear(float InValue) {
        return InValue <= 0.04045f ? InValue / 12.92f : glm::pow((InValue + 0.055f) / 1.055f, 2.4f);
    }
    inline float LinearToSrgb(float InValue) {
        return InValue <= 0.0031308f ? InValue * 12.92f : 1.055f * glm::pow(InValue, 1.0f / 2.4f) - 0.055f;
    }
    inline Color ToLinear(const Color& InColor) {
        return Color(SrgbToLinear(InColor.r), SrgbToLinear(InColor.g), SrgbToLinear(InColor.b), InColor.a);
    }
    inline Color ToSrgb(const Color& InColor) {
        return Color(LinearToSrgb(InColor.r), LinearToSrgb(InColor.g), LinearToSrgb(InColor.b), InColor.a);
    }
}

namespace VecUtils {
    inline const Vec3 Zero = Vec3(0.0f, 0.0f, 0.0f);
    inline const Vec3 One = Vec3(1.0f, 1.0f, 1.0f);
    inline const Vec3 Up = Vec3(0.0f, 1.0f, 0.0f);
    inline const Vec3 Down = Vec3(0.0f, -1.0f, 0.0f);
    inline const Vec3 Right = Vec3(1.0f, 0.0f, 0.0f);
    inline const Vec3 Left = Vec3(-1.0f, 0.0f, 0.0f);
    inline const Vec3 Forward = Vec3(0.0f, 0.0f, 1.0f);
    inline const Vec3 Backward = Vec3(0.0f, 0.0f, -1.0f);
}
