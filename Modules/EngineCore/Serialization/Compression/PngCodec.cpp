#include "PngCodec.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#elif defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "Serialization/ThirdParty/stb/stb_image_write.h"
#undef STB_IMAGE_WRITE_IMPLEMENTATION
#undef STBI_WRITE_NO_STDIO
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif

bool PngCodec::Encode(const byte* InRgbaPixels, uint32_t InWidth, uint32_t InHeight, Array<byte>& OutPng) {
    OutPng.Clear();
    const auto append = [](void* InContext, void* InData, int InSize) {
        std::vector<byte>& png = ((Array<byte>*)InContext)->GetData();
        png.insert(png.end(), (const byte*)InData, (const byte*)InData + InSize);
    };
    return stbi_write_png_to_func(append, &OutPng, (int)InWidth, (int)InHeight, 4, InRgbaPixels, (int)InWidth * 4) != 0;
}
