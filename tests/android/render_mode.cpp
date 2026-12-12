#include "../../platform/android/engine/display_mode.h"
#include "../../platform/android/engine/render_mode.h"
#include <cassert>
#include <vector>
struct Mode { unsigned Width, Height; int Format; bool bHWTnL; };
int main() {
    int w, h;
    assert(AndroidRenderSize(2652, 1200, w, h) && w == 1591 && h == 720);
    std::vector<Mode> modes = {{640,480,1,true}, {1280,720,1,true}, {1680,1050,1,true}};
    bool found = false;
    for (auto m : modes) if (m.Width == unsigned(w) && m.Height == unsigned(h)) found = true;
    assert(!found); // The exact missing mode from the device report.
    assert(AndroidAddRenderMode(modes, w, h, 1));
    assert(modes.back().Width == 1591 && modes.back().Height == 720 && modes.back().Format == 1);
    assert(!AndroidAddRenderMode(modes, w, h, 1)); // no duplicates
    assert(!AndroidAddRenderMode(modes, 0, h, 1));
    // Identical size with another format must not shadow the desktop format.
    assert(AndroidAddRenderMode(modes, w, h, 2));
}
