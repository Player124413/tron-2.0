#pragma once
#include <vector>

// The GLES backend renders to arbitrary-sized textures, even when that size is
// not an enumerated physical display mode. Add the requested Android buffer to
// the candidates *before* the renderer validates their format and HW T&L.
template<class Mode, class Format>
bool AndroidAddRenderMode(std::vector<Mode> &modes, unsigned width, unsigned height, Format format)
{
    if (!width || !height) return false;
    for (const Mode &mode : modes)
        if (mode.Width == width && mode.Height == height && mode.Format == format) return false;
    Mode mode{};
    mode.Width = width;
    mode.Height = height;
    mode.Format = format;
    modes.push_back(mode);
    return true;
}
