#pragma once
// Software conversion used while the Android renderer reads a DTX or builds a texture.
// Source and destination sizes can differ when generating a mip chain.
#include "pixelformat.h"
#include <cstring>
#include <vector>

inline bool AndroidConvertTexture(FormatMgr &manager, const uint8 *source, PFormat &src,
                                  uint32 width, uint32 height, uint8 *dest, PFormat &dst,
                                  uint32 outWidth, uint32 outHeight)
{
    // Legacy allocations may include an empty mip when only one dimension reaches zero.
    if (!outWidth || !outHeight) return true;
    if (!source || !dest || !width || !height) return false;
    if (dst.IsCompressed()) {
        if (src.GetType() != dst.GetType() || width != outWidth || height != outHeight) return false;
        std::memcpy(dest, source, CalcImageSize(src.GetType(), width, height));
        return true;
    }
    const uint32 bpp = dst.GetBytesPerPixel();
    if (!bpp) return false;
    const uint32 paddedW = src.IsCompressed() ? (width + 3) & ~3u : width;
    const uint32 paddedH = src.IsCompressed() ? (height + 3) & ~3u : height;
    if (src.IsCompressed()) {
        const uint32 blockSize = src.GetType() == BPP_S3TC_DXT1 ? 8 : 16;
        const uint32 required = (paddedW / 4) * (paddedH / 4) * blockSize;
        // The legacy DTX reader allocates width*height/2 or width*height bytes. Some
        // tiny mips contain less than a full block, so never read past that allocation.
        if (CalcImageSize(src.GetType(), width, height) < required) {
            std::memset(dest, 0, size_t(outWidth) * outHeight * bpp);
            return true;
        }
    }
    const bool direct = width == outWidth && height == outHeight && paddedW == width && paddedH == height;
    std::vector<uint8> converted;
    if (!direct) converted.resize(size_t(paddedW) * paddedH * bpp);
    FMConvertRequest request;
    request.m_pSrcFormat = &src;
    request.m_pSrc = const_cast<uint8*>(source);
    request.m_SrcPitch = src.IsCompressed() ? 0 : width * src.GetBytesPerPixel();
    request.m_pDestFormat = &dst;
    request.m_pDest = direct ? dest : converted.data();
    request.m_DestPitch = paddedW * bpp;
    request.m_Width = paddedW;
    request.m_Height = paddedH;
    if (manager.ConvertPixels(&request) != LT_OK) return false;
    if (!direct) {
        for (uint32 y = 0; y < outHeight; ++y) {
            const uint32 sy = uint64(y) * height / outHeight;
            for (uint32 x = 0; x < outWidth; ++x) {
                const uint32 sx = uint64(x) * width / outWidth;
                std::memcpy(dest + (size_t(y) * outWidth + x) * bpp,
                            converted.data() + (size_t(sy) * paddedW + sx) * bpp, bpp);
            }
        }
    }
    return true;
}

// Copy a system-memory mip to a locked GLES surface. System-copy flags may
// retain a 32-bit source even when the GPU surface was allocated as 16-bit.
// Treat the source format and the actual surface format independently.
inline bool AndroidUploadTexture(FormatMgr &manager, const uint8 *source, size_t sourceSize,
                                 PFormat &src, uint32 width, uint32 height,
                                 uint8 *dest, size_t destPitch, PFormat &dst,
                                 uint32 destWidth, uint32 destHeight)
{
    if (!source || !dest || !width || !height || width > destWidth || height > destHeight)
        return false;
    if (dst.IsCompressed()) {
        if (src.GetType() != dst.GetType()) return false;
        const size_t blockBytes = src.GetType() == BPP_S3TC_DXT1 ? 8 : 16;
        const size_t rowBytes = ((size_t(width) + 3) / 4) * blockBytes;
        const size_t rows = (size_t(height) + 3) / 4;
        if (rowBytes > destPitch) return false;
        // Incomplete legacy mips cannot be decoded as full blocks.
        for (size_t y = 0; y < rows; ++y) {
            std::memset(dest + y * destPitch, 0, rowBytes);
            if (y * rowBytes + rowBytes <= sourceSize)
                std::memcpy(dest + y * destPitch, source + y * rowBytes, rowBytes);
        }
        return true;
    }
    const size_t bytes = dst.GetBytesPerPixel();
    if (!bytes || size_t(width) * bytes > destPitch) return false;
    const size_t needed = src.IsCompressed()
        ? size_t(CalcImageSize(src.GetType(), width, height))
        : size_t(width) * height * src.GetBytesPerPixel();
    if ((!src.IsCompressed() && !needed) || sourceSize < needed) return false;
    if (!src.IsCompressed() && src.IsSameFormat(&dst)) {
        const size_t rowBytes = size_t(width) * bytes;
        for (size_t y = 0; y < height; ++y)
            std::memcpy(dest + y * destPitch, source + y * rowBytes, rowBytes);
        return true;
    }
    std::vector<uint8> pixels(size_t(width) * height * bytes);
    if (!AndroidConvertTexture(manager, source, src, width, height, pixels.data(), dst, width, height))
        return false;
    for (size_t y = 0; y < height; ++y)
        std::memcpy(dest + y * destPitch, pixels.data() + y * width * bytes, size_t(width) * bytes);
    return true;
}
