#include "../../platform/android/engine/display_mode.h"
#include <cassert>
#include <cstdlib>
int main() {
    int w=0,h=0;
    assert(AndroidRenderSize(2520,1080,w,h) && w==1680 && h==720); // 21:9
    assert(AndroidRenderSize(2400,1080,w,h) && w==1600 && h==720); // 20:9
    assert(AndroidRenderSize(1920,1080,w,h) && w==1280 && h==720); // 16:9
    assert(AndroidRenderSize(1080,2520,w,h) && w==1680 && h==720); // sensor orientation
    assert(AndroidRenderSize(640,480,w,h) && w==640 && h==480);
    assert(!AndroidRenderSize(0,1080,w,h));
}
