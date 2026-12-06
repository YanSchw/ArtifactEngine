#include "Image.h"
#include "RenderingAPI.h"

SharedObjectPtr<Image> Image::Create(const ImageDesc& InImageDesc) {
    AE_ASSERT(RenderingAPI::GetInstance(), "No rendering API instance found!");
    return RenderingAPI::GetInstance()->CreateImage(InImageDesc);
}

bool Image::ReadPixels(uint32_t InX, uint32_t InY, uint32_t InWidth, uint32_t InHeight, void* OutPixels) const {
    (void)InX; (void)InY; (void)InWidth; (void)InHeight; (void)OutPixels;
    return false;
}

bool Image::ReadPixels(Array<byte>& OutPixels) const {
    OutPixels.Resize((size_t)m_Desc.Width * m_Desc.Height * GetBytesPerPixel(m_Desc.Format));
    return ReadPixels(0, 0, m_Desc.Width, m_Desc.Height, OutPixels.Data());
}

SharedObjectPtr<ImageView> ImageView::Create(const ImageViewDesc& InImageViewDesc) {
    AE_ASSERT(RenderingAPI::GetInstance(), "No rendering API instance found!");
    return RenderingAPI::GetInstance()->CreateImageView(InImageViewDesc);
}
SharedObjectPtr<ImageView> ImageView::CreateAttachment(uint32_t InWidth, uint32_t InHeight, ImageFormat InFormat, ImageUsage InUsage) {
    ImageDesc imageDesc;
    imageDesc.Width = InWidth;
    imageDesc.Height = InHeight;
    imageDesc.Format = InFormat;
    imageDesc.Usage = InUsage;

    ImageViewDesc viewDesc;
    viewDesc.ImagePtr = Image::Create(imageDesc);
    viewDesc.Format = InFormat;
    viewDesc.Aspect = IsDepthFormat(InFormat) ? ImageAspect::Depth : ImageAspect::Color;
    return ImageView::Create(viewDesc);
}
