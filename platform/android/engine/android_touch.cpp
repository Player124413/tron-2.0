// SDL touch is read on the engine thread. Game actions bypass keyboard bindings;
// menu clicks use the same SDL mouse events and coordinates as the desktop.
#include "touch_layout.h"
#include <SDL.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include <jni.h>
#include "../../../game/shared/CommandIDs.h"

extern int32_t g_CV_CursorCenter;
namespace {
using namespace TouchLayout;
enum Kind { Menu, Stick, Look, Button, Pause };
struct Finger { SDL_FingerID id; Kind kind; unsigned action; float x, y; };
std::vector<Finger> fingers;
std::vector<SDL_Event> pending;
int width=0, height=0;
unsigned held=0, latched=0;
std::atomic<bool> show{false};
std::atomic<int> stickX1000{0}, stickY1000{0};
bool gameplay() { return g_CV_CursorCenter != 0; } // same signal as the web port

void setAction(unsigned bit, bool down) {
    if (down) { if (!(held & bit)) latched |= bit; held |= bit; }
    else held &= ~bit;
}
void updateStick(float x, float y) {
    float dx = (x * width / height - stickX) / stickRadius;
    float dy = (y - stickY) / stickRadius;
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
    } else if (f.kind == Button) setAction(f.action, false);
    else if (f.kind == Pause) key(SDL_SCANCODE_ESCAPE,false);
}
void releaseAll() { for (const Finger &f : fingers) release(f); fingers.clear(); held=latched=0; }
void down(const SDL_TouchFingerEvent &e) {
    if (width<=0 || height<=0) return;
    float x=e.x*width/height, y=e.y, aspect=float(width)/height;
    Finger f{e.fingerId, Look, 0, e.x, e.y};
    if (!gameplay()) {
        // A second menu finger must not release the first one's click.
        for (const Finger &existing : fingers) if (existing.kind == Menu) return;
        f.kind=Menu; mouse(e.x,e.y,SDL_MOUSEMOTION); mouse(e.x,e.y,SDL_MOUSEBUTTONDOWN);
    } else if (circle(x,y,stickX,stickY,stickRadius*1.2f)) {
        for (const Finger &existing : fingers) if (existing.kind == Stick) return;
        f.kind=Stick; updateStick(e.x,e.y);
    } else if (circle(x,y,aspect-0.14f,0.16f,0.10f)) {
        f.kind=Pause; key(SDL_SCANCODE_ESCAPE,true);
    } else {
        struct Target { float fromRight, y, radius; unsigned action; };
        const Target buttons[]={{0.18f,0.66f,0.125f,Fire}, {0.43f,0.80f,0.095f,Jump},
                                {0.43f,0.55f,0.095f,Use}, {0.18f,0.39f,0.085f,Reload}};
        for (const Target &b: buttons) if (circle(x,y,aspect-b.fromRight,b.y,b.radius)) {
            f.kind=Button; f.action=b.action; setAction(b.action,true); break;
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
    bool active=gameplay();
    static bool last=false;
    if (active!=last) { releaseAll(); last=active; fprintf(stderr,"LTTOUCH: mode=%s %dx%d\n",active?"game":"menu",width,height); }
    show.store(active,std::memory_order_relaxed);
}
extern "C" void lt_android_touch_pump() {
    for (SDL_Event &e:pending) SDL_PushEvent(&e);
    pending.clear();
}
extern "C" void lt_android_touch_actions(uint8_t *actions) {
    unsigned active=held|latched; latched=0;
    struct Mapping { unsigned bit; int command; };
    const Mapping map[]={{Forward,COMMAND_ID_FORWARD},{Back,COMMAND_ID_REVERSE},{Left,COMMAND_ID_STRAFE_LEFT},
        {Right,COMMAND_ID_STRAFE_RIGHT},{Fire,COMMAND_ID_FIRING},{Jump,COMMAND_ID_JUMP},
        {Use,COMMAND_ID_ACTIVATE},{Reload,COMMAND_ID_RELOAD}};
    for (const Mapping &m:map) if (active&m.bit) actions[m.command]=1;
}
extern "C" JNIEXPORT jboolean JNICALL Java_org_tron2_android_TronActivity_nativeShowControls(JNIEnv *,jclass) {
    return show.load(std::memory_order_relaxed) ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT jint JNICALL Java_org_tron2_android_TronActivity_nativeStickX(JNIEnv *,jclass) { return stickX1000.load(); }
extern "C" JNIEXPORT jint JNICALL Java_org_tron2_android_TronActivity_nativeStickY(JNIEnv *,jclass) { return stickY1000.load(); }
