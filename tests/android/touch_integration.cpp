#include <SDL.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "jni.h"
#include "game/shared/CommandIDs.h"
static std::vector<SDL_Event> events;
int32_t g_CV_CursorCenter=0;
extern "C" int SDL_PushEvent(SDL_Event *e) { events.push_back(*e); return 1; }
extern "C" SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode s) {
    if (s == SDL_SCANCODE_ESCAPE) return SDLK_ESCAPE;
    if (s == SDL_SCANCODE_F1) return SDLK_F1;
    if (s == SDL_SCANCODE_SPACE) return SDLK_SPACE;
    return SDLK_UNKNOWN;
}
static int windowWidth=1800, windowHeight=1000;
extern "C" void SDL_GetWindowSize(SDL_Window*, int *w, int *h) { *w=windowWidth; *h=windowHeight; }
extern "C" SDL_bool SDL_SetHint(const char*, const char*) { return SDL_TRUE; }
extern "C" void lt_android_touch_update(SDL_Window*);
extern "C" void lt_android_touch_event(const SDL_Event*);
extern "C" void lt_android_touch_pump();
extern "C" void lt_android_touch_actions(uint8_t*);
extern "C" void Java_org_tron2_android_TronActivity_nativeSetControl(JNIEnv*,jclass,jint,jfloat,jfloat,jfloat,jboolean);
extern "C" void Java_org_tron2_android_TronActivity_nativeApplyControls(JNIEnv*,jclass,jboolean);
extern "C" jboolean Java_org_tron2_android_TronActivity_nativeZoomOn(JNIEnv*,jclass);
extern "C" jboolean Java_org_tron2_android_TronActivity_nativeShowF1(JNIEnv*,jclass);
void check(bool ok, const char *msg) { if (!ok) { fprintf(stderr,"FAIL: %s\n",msg); std::abort(); } }
void finger(Uint32 type, int id, float x, float y) { SDL_Event e{}; e.type=type; e.tfinger.fingerId=id; e.tfinger.x=x; e.tfinger.y=y; lt_android_touch_event(&e); lt_android_touch_pump(); }
int main() {
    lt_android_touch_update(reinterpret_cast<SDL_Window*>(1));
    finger(SDL_FINGERDOWN,1,0.4f,0.3f); finger(SDL_FINGERUP,1,0.4f,0.3f);
    check(events.size()==4,"menu produces move, down, move, up");
    check(events[1].type==SDL_MOUSEBUTTONDOWN && events[1].button.x==720 && events[1].button.y==300,"menu coordinates");
    check(events[3].type==SDL_MOUSEBUTTONUP,"menu release");
    events.clear(); g_CV_CursorCenter=1; lt_android_touch_update(reinterpret_cast<SDL_Window*>(1));
    finger(SDL_FINGERDOWN,1,.24f/1.8f,.73f);
    finger(SDL_FINGERMOTION,1,.12f/1.8f,.61f);
    uint8_t actions[256]{}; lt_android_touch_actions(actions);
    check(actions[COMMAND_ID_FORWARD] && actions[COMMAND_ID_STRAFE_LEFT],"stick forward-left");
    finger(SDL_FINGERDOWN,2,(1.8f-.18f)/1.8f,.66f);
    for (auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(actions[COMMAND_ID_FORWARD] && actions[COMMAND_ID_STRAFE_LEFT] && actions[COMMAND_ID_FIRING],"multitouch fire");
    finger(SDL_FINGERUP,1,.12f/1.8f,.61f); finger(SDL_FINGERUP,2,(1.8f-.18f)/1.8f,.66f);
    for (auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(!actions[COMMAND_ID_FORWARD] && !actions[COMMAND_ID_FIRING],"release");
    finger(SDL_FINGERDOWN,3,.5f,.3f); finger(SDL_FINGERMOTION,3,.6f,.3f);
    check(!events.empty() && events.back().type==SDL_MOUSEMOTION && events.back().motion.xrel==180,"look motion");
    // A tap shorter than a frame must still be delivered once to the game.
    finger(SDL_FINGERDOWN,4,(1.8f-.43f)/1.8f,.80f);
    finger(SDL_FINGERUP,4,(1.8f-.43f)/1.8f,.80f);
    for (auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(actions[COMMAND_ID_JUMP],"short tap is latched");
    for (auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(!actions[COMMAND_ID_JUMP],"short tap is delivered only once");
    finger(SDL_FINGERDOWN,5,(1.8f-.18f)/1.8f,.66f);
    SDL_Event lost{}; lost.type=SDL_WINDOWEVENT; lost.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
    lt_android_touch_event(&lost);
    for (auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(!actions[COMMAND_ID_FIRING],"focus loss releases actions");
    // The same joystick and right-hand controls must remain round at 21:9.
    windowWidth=2520; windowHeight=1080;
    lt_android_touch_update(reinterpret_cast<SDL_Window*>(1));
    constexpr float aspect = 2520.f/1080.f;
    finger(SDL_FINGERDOWN,6,.24f/aspect,.73f);
    finger(SDL_FINGERMOTION,6,.24f/aspect,.60f);
    finger(SDL_FINGERDOWN,7,(aspect-.18f)/aspect,.66f);
    for (auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(actions[COMMAND_ID_FORWARD] && actions[COMMAND_ID_FIRING],"21:9 stick and fire");
    finger(SDL_FINGERUP,6,.24f/aspect,.60f);
    finger(SDL_FINGERUP,7,(aspect-.18f)/aspect,.66f);
    // Next weapon is also an extra action: hide it with the panel closed.
    finger(SDL_FINGERDOWN,79,(aspect-.85f)/aspect,.65f); finger(SDL_FINGERUP,79,(aspect-.85f)/aspect,.65f);
    for(auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(!actions[COMMAND_ID_NEXT_WEAPON],"next weapon hidden with compact controls");
    // Situational buttons such as reload stay hidden until the compact panel is opened.
    finger(SDL_FINGERDOWN,80,(aspect-.18f)/aspect,.39f); finger(SDL_FINGERUP,80,(aspect-.18f)/aspect,.39f);
    for(auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(!actions[COMMAND_ID_RELOAD],"reload hidden with compact controls");
    // Extra actions must not fire while the compact panel is closed.
    finger(SDL_FINGERDOWN,8,.55f/aspect,.16f); finger(SDL_FINGERUP,8,.55f/aspect,.16f);
    for(auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(!actions[COMMAND_ID_CHOOSE_1],"closed panel ignores choices");
    // F1 stays available with the compact panel closed and sends a complete keyboard tap.
    events.clear();
    finger(SDL_FINGERDOWN,90,.40f/aspect,.16f); finger(SDL_FINGERUP,90,.40f/aspect,.16f);
    check(events.size()==2 && events[0].type==SDL_KEYDOWN && events[0].key.keysym.scancode==SDL_SCANCODE_F1 &&
        events[0].key.keysym.sym==SDLK_F1 && events[1].type==SDL_KEYUP && events[1].key.keysym.scancode==SDL_SCANCODE_F1,
        "F1 stays visible and sends a complete SDL F1 press while the panel is closed");
    finger(SDL_FINGERDOWN,9,.27f/aspect,.16f); finger(SDL_FINGERUP,9,.27f/aspect,.16f);
    // The six decision buttons deliver distinct retail commands, including taps shorter than a frame.
    for(int i=0;i<6;i++) {
        float x=(.55f+i*.14f)/aspect;
        finger(SDL_FINGERDOWN,10+i,x,.16f); finger(SDL_FINGERUP,10+i,x,.16f);
        for(auto &v:actions) v=0;
        lt_android_touch_actions(actions);
        check(actions[COMMAND_ID_CHOOSE_1+i],"decision action");
    }
    // Zoom is a tap-to-toggle command: each new tap sends one zoom step and flips the indicator.
    float zoomX=(aspect-.85f)/aspect;
    finger(SDL_FINGERDOWN,40,zoomX,.48f); finger(SDL_FINGERUP,40,zoomX,.48f);
    for(auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(actions[COMMAND_ID_ZOOM_IN] && Java_org_tron2_android_TronActivity_nativeZoomOn(nullptr,nullptr),"zoom on tap");
    for(auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(!actions[COMMAND_ID_ZOOM_IN],"zoom pulse is not repeated while toggled on");
    finger(SDL_FINGERDOWN,41,zoomX,.48f); finger(SDL_FINGERUP,41,zoomX,.48f);
    for(auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(actions[COMMAND_ID_ZOOM_IN] && !Java_org_tron2_android_TronActivity_nativeZoomOn(nullptr,nullptr),"second zoom tap turns indicator off");
    // On 16:9 the sixth choice overlaps SUBS; the open panel must take precedence.
    windowWidth=1800; windowHeight=1000; lt_android_touch_update(reinterpret_cast<SDL_Window*>(1));
    finger(SDL_FINGERDOWN,29,1.25f/1.8f,.16f); finger(SDL_FINGERUP,29,1.25f/1.8f,.16f);
    for(auto &v:actions) v=0;
    lt_android_touch_actions(actions);
    check(actions[COMMAND_ID_CHOOSE_6] && !actions[COMMAND_ID_SUBROUTINE_MENU],"panel priority on 16:9");
    windowWidth=2520; windowHeight=1080; lt_android_touch_update(reinterpret_cast<SDL_Window*>(1));
    events.clear();
    finger(SDL_FINGERDOWN,30,.45f/aspect,.32f); finger(SDL_FINGERUP,30,.45f/aspect,.32f);
    check(events.size()==2 && events[0].type==SDL_KEYDOWN && events[0].key.keysym.scancode==SDL_SCANCODE_SPACE && events[1].type==SDL_KEYUP,"skip sends Space");
    // F1 remains visible and tappable on the in-game subroutine interface, where other controls hide.
    events.clear(); g_CV_CursorCenter=0; lt_android_touch_update(reinterpret_cast<SDL_Window*>(1));
    check(Java_org_tron2_android_TronActivity_nativeShowF1(nullptr,nullptr)==JNI_TRUE,"F1 remains visible on game interface screens");
    finger(SDL_FINGERDOWN,91,.40f/aspect,.16f); finger(SDL_FINGERUP,91,.40f/aspect,.16f);
    check(events.size()==2 && events[0].type==SDL_KEYDOWN && events[0].key.keysym.scancode==SDL_SCANCODE_F1 &&
        events[1].type==SDL_KEYUP && events[1].key.keysym.scancode==SDL_SCANCODE_F1,"F1 tap works on the in-game interface");
    g_CV_CursorCenter=1; lt_android_touch_update(reinterpret_cast<SDL_Window*>(1));
    // Changed layout is applied atomically on the engine thread and stops a held action.
    finger(SDL_FINGERDOWN,31,(aspect-.18f)/aspect,.66f);
    Java_org_tron2_android_TronActivity_nativeSetControl(nullptr,nullptr,1,.7f,.6f,.08f,JNI_TRUE);
    Java_org_tron2_android_TronActivity_nativeApplyControls(nullptr,nullptr,JNI_TRUE);
    lt_android_touch_update(reinterpret_cast<SDL_Window*>(1));
    for(auto &v:actions) v=0;
        lt_android_touch_actions(actions);
    check(!actions[COMMAND_ID_FIRING],"layout change releases held action");
    finger(SDL_FINGERDOWN,32,.7f/aspect,.6f); finger(SDL_FINGERUP,32,.7f/aspect,.6f);
    for(auto &v:actions) v=0;
        lt_android_touch_actions(actions);
    check(actions[COMMAND_ID_FIRING],"moved and resized fire button");
    Java_org_tron2_android_TronActivity_nativeApplyControls(nullptr,nullptr,JNI_FALSE);
    lt_android_touch_update(reinterpret_cast<SDL_Window*>(1));
    finger(SDL_FINGERDOWN,33,.7f/aspect,.6f); finger(SDL_FINGERUP,33,.7f/aspect,.6f);
    for(auto &v:actions) v=0;
        lt_android_touch_actions(actions);
    check(!actions[COMMAND_ID_FIRING],"disabled touch does not send actions");
    events.clear(); g_CV_CursorCenter=0; lt_android_touch_update(reinterpret_cast<SDL_Window*>(1));
    finger(SDL_FINGERDOWN,34,.4f,.3f); finger(SDL_FINGERUP,34,.4f,.3f);
    check(events.size()==4 && events[1].type==SDL_MOUSEBUTTONDOWN,"menu remains touch accessible when controls disabled");
    printf("touch integration: OK\n");
}
