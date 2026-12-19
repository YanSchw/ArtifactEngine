#pragma once

const float PI = 3.14159265359;

float DistributionGGX(float InNoH, float InRoughness) {
    float alpha = InRoughness * InRoughness;
    float alpha2 = alpha * alpha;
    float denominator = max(InNoH * InNoH * (alpha2 - 1.0) + 1.0, 1e-6);
    return alpha2 / (PI * denominator * denominator);
}

float VisibilitySmithJointGGX(float InNoL, float InNoV, float InRoughness) {
    float alpha = InRoughness * InRoughness;
    float alpha2 = alpha * alpha;
    float termV = InNoL * sqrt(InNoV * InNoV * (1.0 - alpha2) + alpha2);
    float termL = InNoV * sqrt(InNoL * InNoL * (1.0 - alpha2) + alpha2);
    return 0.5 / max(termV + termL, 1e-6);
}

vec3 FresnelSchlick(float InCosTheta, vec3 InF0) {
    float f = clamp(1.0 - InCosTheta, 0.0, 1.0);
    float f2 = f * f;
    return InF0 + (1.0 - InF0) * (f2 * f2 * f);
}

vec3 CalculateSpecularBRDF(float InNoL, float InNoV, float InNoH, vec3 InF, float InRoughness) {
    return DistributionGGX(InNoH, InRoughness) * VisibilitySmithJointGGX(InNoL, InNoV, InRoughness) * InF;
}

vec3 CalculateDiffuseBRDF(vec3 InBaseColor, vec3 InF, float InMetallic) {
    vec3 kD = (1.0 - InF) * (1.0 - InMetallic);
    return kD * InBaseColor / PI;
}

vec2 EnvironmentBRDF(float InNoV, float InRoughness) {
    const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
    const vec4 c1 = vec4(1.0, 0.0425, 1.04, -0.04);
    vec4 r = InRoughness * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28 * InNoV)) * r.x + r.y;
    return vec2(-1.04, 1.04) * a004 + r.zw;
}
