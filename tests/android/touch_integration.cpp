#include <SDL.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "game/shared/CommandIDs.h"
static std::vector<SDL_Event> events;
int32_t g_CV_CursorCenter=0;
extern "C" int SDL_PushEvent(SDL_Event *e) { events.push_back(*e); return 1; }
extern "C" SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode s) { return s == SDL_SCANCODE_ESCAPE ? SDLK_ESCAPE : SDLK_UNKNOWN; }
static int windowWidth=1800, windowHeight=1000;
extern "C" void SDL_GetWindowSize(SDL_Window*, int *w, int *h) { *w=windowWidth; *h=windowHeight; }
extern "C" SDL_bool SDL_SetHint(const char*, const char*) { return SDL_TRUE; }
extern "C" void lt_android_touch_update(SDL_Window*);
extern "C" void lt_android_touch_event(const SDL_Event*);
extern "C" void lt_android_touch_pump();
extern "C" void lt_android_touch_actions(uint8_t*);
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
    printf("touch integration: OK\n");
}
