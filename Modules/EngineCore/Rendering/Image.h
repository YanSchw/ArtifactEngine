#pragma once
#include "CoreMinimal.h"
#include "Common/Types.h"
#include "Image.gen.h"

ARTIFACT_ENUM();
enum class ImageFormat {
    None,

    RGBA8,
    BGRA8,
    RGBA16F,
    RGBA32F,
    R32UI,
    R8UI,

    Depth24Stencil8,
    Depth32F,

    RGBA8_SRGB
};


ARTIFACT_ENUM();
enum class ImageUsage : uint32_t {
    None            = 0,
    TransferSrc     = 1 << 0,
    TransferDst     = 1 << 1,
    Sampled         = 1 << 2,
    Storage         = 1 << 3,
    ColorAttachment = 1 << 4,
    DepthStencil    = 1 << 5,
    Transient       = 1 << 6
};

ARTIFACT_ENUM();
enum class SampleCount : uint32_t {
    None = 1,
    X2   = 2,
    X4   = 4,
    X8   = 8
};

inline bool IsMultisampled(SampleCount InSamples) { return InSamples != SampleCount::None; }

inline bool IsDepthFormat(ImageFormat InFormat) { return InFormat == ImageFormat::Depth24Stencil8 || InFormat == ImageFormat::Depth32F; }

inline bool IsSrgbFormat(ImageFormat InFormat) { return InFormat == ImageFormat::RGBA8_SRGB; }

inline bool IsIntegerFormat(ImageFormat InFormat) { return InFormat == ImageFormat::R32UI || InFormat == ImageFormat::R8UI; }

inline uint32_t GetBytesPerPixel(ImageFormat InFormat) {
    switch (InFormat) {
        case ImageFormat::None:    return 0;
        case ImageFormat::R8UI:    return 1;
        case ImageFormat::RGBA16F: return 8;
        case ImageFormat::RGBA32F: return 16;
        default:                   return 4;
    }
}

ARTIFACT_ENUM();
enum class ImageAspect {
    Color,
    Depth,
    Stencil,
    DepthStencil
};


ARTIFACT_ENUM();
enum class ImageViewType {
    Type2D,
    Type2DArray,
    Cube,
    CubeArray
};

struct ImageDesc {
    uint32_t Width = 1;
    uint32_t Height = 1;
    uint32_t Depth = 1;

    uint32_t MipLevels = 1;
    uint32_t ArrayLayers = 1;

    ImageFormat Format = ImageFormat::RGBA8;
    ImageUsage Usage = ImageUsage::Sampled;

    /** Anything but None makes this a multisampled image. Multisampled images can only be used as
     *  render pass attachments - they cannot be sampled, copied or read back until resolved. */
    SampleCount Samples = SampleCount::None;

    bool GenerateMips = false;
};

class Image : public Object {
public:
    ARTIFACT_CLASS();
    virtual ~Image() = default;

    const ImageDesc& GetDesc() const { return m_Desc; }
    bool HasUsage(ImageUsage InUsage) const { return (m_Desc.Usage & InUsage) != ImageUsage::None; }

    /** Copies a region of the first mip and layer into OutPixels, tightly packed in the image's own row
     *  order. Needs TransferSrc usage and sees only frames the GPU has finished. Stalls the GPU! */
    virtual bool ReadPixels(uint32_t InX, uint32_t InY, uint32_t InWidth, uint32_t InHeight, void* OutPixels) const;
    bool ReadPixels(Array<byte>& OutPixels) const;

    static SharedObjectPtr<Image> Create(const ImageDesc& InImageDesc);
protected:
    ImageDesc m_Desc;
};

struct ImageViewDesc {
    SharedObjectPtr<Image> ImagePtr;

    ImageViewType ViewType = ImageViewType::Type2D;
    ImageFormat Format = ImageFormat::RGBA8;

    uint32_t BaseMip = 0;
    uint32_t MipCount = 1;

    uint32_t BaseLayer = 0;
    uint32_t LayerCount = 1;

    ImageAspect Aspect = ImageAspect::Color;
};

class ImageView : public Object {
public:
    ARTIFACT_CLASS();
    virtual ~ImageView() = default;

    const ImageViewDesc& GetDesc() const { return m_Desc; }

    static SharedObjectPtr<ImageView> Create(const ImageViewDesc& InImageViewDesc);
    static SharedObjectPtr<ImageView> CreateAttachment(uint32_t InWidth, uint32_t InHeight, ImageFormat InFormat, ImageUsage InUsage);
protected:
    ImageViewDesc m_Desc;
};
