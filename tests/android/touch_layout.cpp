#include "../../platform/android/engine/touch_layout.h"
#include <cassert>
using namespace TouchLayout;
int main() {
    assert(stick(0,0)==0);
    assert(stick(0,-1)==Forward);
    assert(stick(0,1)==Back);
    assert(stick(-1,0)==Left);
    assert(stick(1,0)==Right);
    assert(stick(-.7f,-.7f)==(Left|Forward));
    assert(stick(.7f,.7f)==(Right|Back));
    assert(stick(.1f,-.1f)==0);
    assert(circle(1,1,1,1,.2f));
    assert(!circle(1.3f,1,1,1,.2f));
}
