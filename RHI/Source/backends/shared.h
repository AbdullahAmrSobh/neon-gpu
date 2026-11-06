#pragma once

#include <RHI/RHI.h>

namespace RHI
{
    // Replaces the "all" sentinels with real counts and masks the aspects to what `image` has.
    inline ImageSubresourceRange ResolveSubresource(ImageSubresourceRange subresource, const ImageSubresourceRange& image)
    {
        if (subresource.mipLevelCount == AllMipLevels)
            subresource.mipLevelCount = image.mipLevelCount - subresource.mipBase;
        if (subresource.arrayCount == AllLayers)
            subresource.arrayCount = image.arrayCount - subresource.arrayBase;
        subresource.imageAspects &= image.imageAspects;
        return subresource;
    }
} // namespace RHI
