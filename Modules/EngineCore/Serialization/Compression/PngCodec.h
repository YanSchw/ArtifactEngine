#pragma once
#include "Common/Array.h"
#include "Common/Types.h"

class PngCodec {
public:
    static bool Encode(const byte* InRgbaPixels, uint32_t InWidth, uint32_t InHeight, Array<byte>& OutPng);
};
