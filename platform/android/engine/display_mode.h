#pragma once
#include <cstdint>

// Keep the display aspect at a practical render height: the original UI stores
// scaled glyph heights in uint8_t, so full-resolution phone buffers can overflow.
// The result is scaled to the full SDL surface by the GLES presenter.
inline bool AndroidRenderSize(int displayWidth, int displayHeight, int &width, int &height)
{
    if (displayWidth <= 0 || displayHeight <= 0) return false;
    if (displayWidth < displayHeight) { int t = displayWidth; displayWidth = displayHeight; displayHeight = t; }
    height = displayHeight > 720 ? 720 : displayHeight;
    width = int((int64_t(displayWidth) * height + displayHeight / 2) / displayHeight);
    return width > 0 && height > 0;
}
