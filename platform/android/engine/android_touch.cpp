// SDL touch is read on the engine thread. Game actions bypass keyboard bindings;
// menu clicks use the same SDL mouse events and coordinates as the desktop.
#include "touch_layout.h"
#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include <jni.h>
#include <mutex>
#include "../../../game/shared/CommandIDs.h"

extern int32_t g_CV_CursorCenter;
namespace {
using namespace TouchLayout;
enum Kind { Menu, Stick, Look, Button, Pause, Skip, F1 };
struct Control { float x,y,r; bool enabled; }; // x<0 is an offset from the right edge
constexpr unsigned count=23;
Control controls[count] = {
 { .24f,.73f,.20f,true }, {-.18f,.66f,.125f,true}, {-.43f,.80f,.095f,true},
 {-.43f,.55f,.095f,true}, {-.18f,.39f,.085f,true}, {-.14f,.16f,.10f,true},
 {-.64f,.83f,.075f,true}, {-.64f,.63f,.075f,true}, {-.85f,.82f,.07f,true},
 {-.85f,.65f,.07f,true}, {-.64f,.18f,.075f,true},
 { .55f,.16f,.055f,true}, { .69f,.16f,.055f,true}, { .83f,.16f,.055f,true},
 { .97f,.16f,.055f,true}, {1.11f,.16f,.055f,true}, {1.25f,.16f,.055f,true},
 {-.42f,.18f,.075f,true}, {-.85f,.48f,.07f,true}, {-.64f,.40f,.07f,true},
 { .45f,.32f,.065f,true}, { .27f,.16f,.065f,true}, { .40f,.16f,.055f,true}
};
std::mutex configMutex;
Control requested[count];
bool configPending=false, touchEnabled=true, requestedEnabled=true;
std::atomic<bool> show{false}, expanded{false}, showF1InInterface{false};
bool applyConfig() {
    std::lock_guard<std::mutex> lock(configMutex);
    if (!configPending) return false;
    std::memcpy(controls,requested,sizeof(controls)); touchEnabled=requestedEnabled; configPending=false;
    if (!touchEnabled) showF1InInterface.store(false);
    return true;
}
float controlX(const Control &c, float aspect) {
    const float x = c.x < 0 ? aspect + c.x : c.x;
    // Keep the complete hit target on screen, including user-edited layouts and narrow displays.
    return aspect <= 2 * c.r ? aspect * .5f : std::clamp(x, c.r, aspect - c.r);
}
float controlY(const Control &c) {
    return c.r >= .5f ? .5f : std::clamp(c.y, c.r, 1.0f - c.r);
}
unsigned controlBit(unsigned i) { return 1u << (i+3); }

struct Finger { SDL_FingerID id; Kind kind; unsigned action; float x, y; };
std::vector<Finger> fingers;
std::vector<SDL_Event> pending;
int width=0, height=0;
unsigned held=0, latched=0;
// Primary controls remain visible; secondary actions open only on demand.
// Keep the on-screen controller deliberately small: move + fire, jump, use and pause.
// Reload, defence, weapon switching, dialogue choices and other situational actions live
// behind the single expandable button.
bool secondary(unsigned i) { return i==4 || i==6 || i==7 || i==8 || i==9 || i==10 || (i>=11 && i<=20); }
std::atomic<int> stickX1000{0}, stickY1000{0};
std::atomic<bool> zoomOn{false}, zoomPulse{false};
constexpr unsigned ZoomBit = 1u << (18+3);
bool gameplay() { return g_CV_CursorCenter != 0; } // same signal as the web port

void setAction(unsigned bit, bool down) {
    if (down) {
        if (!(held & bit)) {
            if (bit == ZoomBit) { zoomOn.store(!zoomOn.load()); zoomPulse.store(true); }
            else latched |= bit;
        }
        held |= bit;
    } else held &= ~bit;
}
void updateStick(float x, float y) {
    float dx = (x * width / height - controlX(controls[0], float(width)/height)) / controls[0].r;
    float dy = (y - controlY(controls[0])) / controls[0].r;
    float len = std::sqrt(dx*dx+dy*dy);
    if (len > 1) { dx /= len; dy /= len; }
    const unsigned mask = stick(dx,dy);
    for (unsigned bit : {Forward, Back, Left, Right}) setAction(bit, (mask & bit) != 0);
    stickX1000.store((int)(dx*1000), std::memory_order_relaxed);
    stickY1000.store((int)(dy*1000), std::memory_order_relaxed);
}
void mouse(float x, float y, int type) {
    SDL_Event e{};
    e.type = type;
    if (type == SDL_MOUSEMOTION) { e.motion.x = int(x*width); e.motion.y = int(y*height); }
    else { e.button.button=SDL_BUTTON_LEFT; e.button.state=type==SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
           e.button.clicks=1; e.button.x=int(x*width); e.button.y=int(y*height); }
    pending.push_back(e);
}
void key(SDL_Scancode code, bool down) {
    SDL_Event e{}; e.type=down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.state=down ? SDL_PRESSED : SDL_RELEASED; e.key.keysym.scancode=code;
    e.key.keysym.sym=SDL_GetKeyFromScancode(code); pending.push_back(e);
}
void release(const Finger &f) {
    if (f.kind == Menu) { mouse(f.x,f.y,SDL_MOUSEMOTION); mouse(f.x,f.y,SDL_MOUSEBUTTONUP); }
    else if (f.kind == Stick) {
        for (unsigned bit : {Forward, Back, Left, Right}) setAction(bit, false);
        stickX1000.store(0); stickY1000.store(0);
    } else if (f.kind == Button) {
        bool other=false; for (const Finger &p : fingers) if (p.id!=f.id && p.kind==Button && p.action==f.action) other=true;
        if (!other) setAction(f.action, false);
    } else if (f.kind == Pause) key(SDL_SCANCODE_ESCAPE,false);
    else if (f.kind == Skip) key(SDL_SCANCODE_SPACE,false);
    else if (f.kind == F1) key(SDL_SCANCODE_F1,false);
}
void releaseAll() { for (const Finger &f : fingers) release(f); fingers.clear(); held=latched=0; zoomPulse.store(false); }
void down(const SDL_TouchFingerEvent &e) {
    if (width<=0 || height<=0 || (!touchEnabled && gameplay())) return;
    float x=e.x*width/height, y=e.y, aspect=float(width)/height;
    Finger f{e.fingerId, Look, 0, e.x, e.y};
    if (!gameplay()) {
        // Keep the F1 shortcut available on the subroutine screen after gameplay hides
        // the rest of the touch overlay. Other interface screens retain normal mouse input.
        if (touchEnabled && showF1InInterface.load() && controls[22].enabled &&
            circle(x,y,controlX(controls[22],aspect),controlY(controls[22]),controls[22].r)) {
            f.kind=F1; key(SDL_SCANCODE_F1,true); fingers.push_back(f); return;
        }
        // A second menu finger must not release the first one's click.
        for (const Finger &existing : fingers) if (existing.kind == Menu) return;
        f.kind=Menu; mouse(e.x,e.y,SDL_MOUSEMOTION); mouse(e.x,e.y,SDL_MOUSEBUTTONDOWN);
    } else if (controls[0].enabled && circle(x,y,controlX(controls[0],aspect),controlY(controls[0]),controls[0].r*1.2f)) {
        for (const Finger &existing : fingers) if (existing.kind == Stick) return;
        f.kind=Stick; updateStick(e.x,e.y);
    } else {
        // The toggle always wins; when the panel is open, its controls win over
        // overlapping primary controls on narrower screens.
        for (unsigned pass=0; pass<3; ++pass) {
          for (unsigned i=1; i<count; ++i) {
            const bool extra=secondary(i);
            if ((pass==0 && i!=21) || (pass==1 && (i==21 || !extra)) ||
                (pass==2 && (i==21 || extra))) continue;
            const Control &c=controls[i];
            if (!c.enabled || (extra && !expanded.load()) || !circle(x,y,controlX(c,aspect),controlY(c),c.r)) continue;
            if (i==21) { expanded.store(!expanded.load()); return; }
            if (i==5) { f.kind=Pause; key(SDL_SCANCODE_ESCAPE,true); }
            else if (i==20) { f.kind=Skip; key(SDL_SCANCODE_SPACE,true); }
            else if (i==22) { f.kind=F1; key(SDL_SCANCODE_F1,true); }
            else { f.kind=Button; f.action=controlBit(i); setAction(f.action,true); }
            fingers.push_back(f); return;
          }
        }
    }
    fingers.push_back(f);
}
void event(const SDL_Event *e) {
    if (e->type==SDL_WINDOWEVENT && e->window.event==SDL_WINDOWEVENT_FOCUS_LOST) { releaseAll(); return; }
    if (e->type==SDL_FINGERDOWN) { down(e->tfinger); return; }
    if (e->type!=SDL_FINGERMOTION && e->type!=SDL_FINGERUP) return;
    for (size_t i=0;i<fingers.size();++i) if (fingers[i].id==e->tfinger.fingerId) {
        Finger &f=fingers[i]; float x=e->tfinger.x,y=e->tfinger.y;
        if (e->type==SDL_FINGERMOTION) {
            if (f.kind==Menu) mouse(x,y,SDL_MOUSEMOTION);
            else if (f.kind==Stick && height>0) updateStick(x,y);
            else if (f.kind==Look) {
                SDL_Event m{}; m.type=SDL_MOUSEMOTION;
                m.motion.xrel=int(std::lround((x-f.x)*width)); m.motion.yrel=int(std::lround((y-f.y)*height));
                pending.push_back(m);
            }
            f.x=x; f.y=y;
        } else { f.x=x; f.y=y; release(f); fingers.erase(fingers.begin()+i); }
        return;
    }
}
}
extern "C" void lt_android_touch_init() { SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS,"0"); }
extern "C" void lt_android_touch_event(const SDL_Event *e) { event(e); }
extern "C" void lt_android_touch_update(SDL_Window *window) {
    if (window) SDL_GetWindowSize(window,&width,&height);
    if (applyConfig()) releaseAll();
    bool active=gameplay();
    static bool last=false;
    if (active!=last) {
        if (active) showF1InInterface.store(false);
        else if (last) showF1InInterface.store(touchEnabled);
        releaseAll(); expanded.store(false); last=active;
        fprintf(stderr,"LTTOUCH: mode=%s %dx%d\n",active?"game":"menu",width,height);
    }
    show.store(active && touchEnabled,std::memory_order_relaxed);
}
extern "C" void lt_android_touch_pump() {
    for (SDL_Event &e:pending) SDL_PushEvent(&e);
    pending.clear();
}
extern "C" void lt_android_touch_actions(uint8_t *actions) {
    unsigned active=held|latched; latched=0;
    struct Mapping { unsigned bit; int command; };
    const Mapping map[]={{Forward,COMMAND_ID_FORWARD},{Back,COMMAND_ID_REVERSE},{Left,COMMAND_ID_STRAFE_LEFT},
        {Right,COMMAND_ID_STRAFE_RIGHT},{controlBit(1),COMMAND_ID_FIRING},{controlBit(2),COMMAND_ID_JUMP},
        {controlBit(3),COMMAND_ID_ACTIVATE},{controlBit(4),COMMAND_ID_RELOAD},
        {controlBit(6),COMMAND_ID_DUCK},{controlBit(7),COMMAND_ID_DEFEND},
        {controlBit(8),COMMAND_ID_PREV_WEAPON},{controlBit(9),COMMAND_ID_NEXT_WEAPON},
        {controlBit(10),COMMAND_ID_SUBROUTINE_MENU},
        {controlBit(11),COMMAND_ID_CHOOSE_1},{controlBit(12),COMMAND_ID_CHOOSE_2},
        {controlBit(13),COMMAND_ID_CHOOSE_3},{controlBit(14),COMMAND_ID_CHOOSE_4},
        {controlBit(15),COMMAND_ID_CHOOSE_5},{controlBit(16),COMMAND_ID_CHOOSE_6},
        {controlBit(17),COMMAND_ID_VIEW_EMAIL},{controlBit(19),COMMAND_ID_TOGGLE_LC_CAMERA}};
    for (const Mapping &m:map) if (active&m.bit) actions[m.command]=1;
    if (zoomPulse.exchange(false)) actions[COMMAND_ID_ZOOM_IN]=1;
}
extern "C" JNIEXPORT jboolean JNICALL Java_org_tron2_android_TronActivity_nativeShowControls(JNIEnv *,jclass) {
    return show.load(std::memory_order_relaxed) ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_org_tron2_android_TronActivity_nativeShowF1(JNIEnv *,jclass) {
    return (show.load(std::memory_order_relaxed) || showF1InInterface.load()) ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL Java_org_tron2_android_TronActivity_nativeExpanded(JNIEnv *,jclass) { return expanded.load() ? JNI_TRUE : JNI_FALSE; }
extern "C" JNIEXPORT jint JNICALL Java_org_tron2_android_TronActivity_nativeStickX(JNIEnv *,jclass) { return stickX1000.load(); }
extern "C" JNIEXPORT jint JNICALL Java_org_tron2_android_TronActivity_nativeStickY(JNIEnv *,jclass) { return stickY1000.load(); }
extern "C" JNIEXPORT jboolean JNICALL Java_org_tron2_android_TronActivity_nativeZoomOn(JNIEnv *,jclass) { return zoomOn.load() ? JNI_TRUE : JNI_FALSE; }

// Configuration is published in one transaction so input never sees a partial layout.
extern "C" JNIEXPORT void JNICALL Java_org_tron2_android_TronActivity_nativeSetControl(JNIEnv *,jclass,jint index,jfloat x,jfloat y,jfloat r,jboolean enabled) {
    if (index < 0 || index >= int(count) || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(r) || r < .03f || r > .35f || y < 0 || y > 1 || x < -4 || x > 4) return;
    std::lock_guard<std::mutex> lock(configMutex);
    requested[index]={x,y,r,enabled==JNI_TRUE};
}
extern "C" JNIEXPORT void JNICALL Java_org_tron2_android_TronActivity_nativeApplyControls(JNIEnv *,jclass,jboolean enabled) {
    std::lock_guard<std::mutex> lock(configMutex);
    requestedEnabled=enabled==JNI_TRUE; configPending=true;
}
