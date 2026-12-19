#pragma once
#include "RHI/Image.h"

/** What a Deferred material writes, in output location order, and where the lighting reads it back.
 *  Mirrored by /Shaders/Deferred/Common.glsl. */
struct GBufferLayout {
    static constexpr int32_t Albedo = 0;
    static constexpr int32_t Normal = 1;
    static constexpr int32_t Emissive = 2;
    static constexpr int32_t NodeId = 3;
    static constexpr int32_t ShadingMask = 4;
    static constexpr int32_t Material = 5;
    static constexpr int32_t CustomData = 6;
    static constexpr int32_t AttachmentCount = 7;

    /** Decals write the attachments below this one and never the rest. */
    static constexpr int32_t DecalAttachmentCount = NodeId;

    static constexpr ImageFormat GetFormat(int32_t InAttachment) {
        return InAttachment == ShadingMask ? ImageFormat::R8UI
             : InAttachment == Albedo || InAttachment == CustomData ? ImageFormat::RGBA8_SRGB
             : InAttachment == Normal || InAttachment == Emissive   ? ImageFormat::RGBA16F
                                                                     : ImageFormat::RGBA8;
    }
    static constexpr ImageFormat DepthFormat = ImageFormat::Depth32F;

    /** Attachments up to the shading mask are sampled at FirstBinding + i with the depth right after them;
     *  the later ones continue at LateBinding. */
    static constexpr uint32_t FirstBinding = 3;
    static constexpr uint32_t ShadingMaskBinding = FirstBinding + ShadingMask;
    static constexpr uint32_t DepthBinding = ShadingMaskBinding + 1;
    static constexpr uint32_t LateBinding = 10;

    static constexpr uint32_t GetBinding(int32_t InAttachment) {
        return InAttachment <= ShadingMask ? FirstBinding + InAttachment : LateBinding + (InAttachment - Material);
    }
};
