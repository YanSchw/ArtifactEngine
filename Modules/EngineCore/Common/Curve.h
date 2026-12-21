#pragma once
#include "Common/Array.h"
#include "Common/Types.h"
#include "Object/Enum.h"
#include "Object/Struct.h"
#include "Curve.gen.h"

ARTIFACT_ENUM();
enum class CurveInterpolation : uint8_t {
    Linear = 0,
    Smooth = 1
};

struct FloatCurveKey {
    ARTIFACT_STRUCT();

    FloatCurveKey() = default;
    FloatCurveKey(float InTime, float InValue) : Time(InTime), Value(InValue) {}

    PROPERTY(Range = (0, 1))
    float Time = 0.0f;

    PROPERTY()
    float Value = 1.0f;
};

/** Evaluates to 1 without keys. */
struct FloatCurve {
    ARTIFACT_STRUCT();

    FloatCurve() = default;
    FloatCurve(const Array<FloatCurveKey>& InKeys, CurveInterpolation InInterpolation = CurveInterpolation::Linear)
        : Keys(InKeys), Interpolation(InInterpolation) {}

    float Evaluate(float InTime) const;

    PROPERTY()
    Array<FloatCurveKey> Keys;

    PROPERTY()
    CurveInterpolation Interpolation = CurveInterpolation::Linear;
};

struct ColorGradientKey {
    ARTIFACT_STRUCT();

    ColorGradientKey() = default;
    ColorGradientKey(float InTime, const Color& InValue) : Time(InTime), Value(InValue) {}

    PROPERTY(Range = (0, 1))
    float Time = 0.0f;

    PROPERTY()
    Color Value = Color(1.0f);
};

/** Evaluates to white without keys. */
struct ColorGradient {
    ARTIFACT_STRUCT();

    ColorGradient() = default;
    ColorGradient(const Array<ColorGradientKey>& InKeys, CurveInterpolation InInterpolation = CurveInterpolation::Linear)
        : Keys(InKeys), Interpolation(InInterpolation) {}

    Color Evaluate(float InTime) const;

    PROPERTY()
    Array<ColorGradientKey> Keys;

    PROPERTY()
    CurveInterpolation Interpolation = CurveInterpolation::Linear;
};
