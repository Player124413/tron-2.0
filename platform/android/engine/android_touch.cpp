// Touch events are translated on the engine thread into the existing SDL input path.
// The transparent Android view draws the same zones without intercepting input.

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include <SDL.h>

#include "iltclient.h"
#include "iltcursor.h"
#include "ltmodule.h" // define_holder

#if defined(__ANDROID__)
#include <android/log.h>
#include <jni.h>
#else
#define ANDROID_LOG_INFO 4
#endif

namespace
{
enum ZoneKind
{
    ZONE_KEY,  // presses a key while the finger is down
    ZONE_FIRE, // presses the left mouse button, in the game only
    ZONE_LOOK, // turns the view with the motion of the finger
};

struct Zone
{
    float x0, y0, x1, y1; // fractions of the window
    ZoneKind kind;
    SDL_Scancode key; // ZONE_KEY only
    const char *pLabel;
};

// A thumb reaches the lower corners of a phone.
const Zone g_Zones[] = {
    {0.90f, 0.00f, 1.00f, 0.16f, ZONE_KEY, SDL_SCANCODE_ESCAPE, "MENU"},
    // Left thumb: movement. The game moves on a keyboard, W A S D.
    {0.00f, 0.40f, 0.15f, 0.70f, ZONE_KEY, SDL_SCANCODE_W, "FWD"},
    {0.00f, 0.70f, 0.15f, 1.00f, ZONE_KEY, SDL_SCANCODE_S, "BACK"},
    {0.15f, 0.70f, 0.30f, 1.00f, ZONE_KEY, SDL_SCANCODE_A, "LEFT"},
    {0.15f, 0.40f, 0.30f, 0.70f, ZONE_KEY, SDL_SCANCODE_D, "RIGHT"},
    // Right thumb: the actions. Fire is the left mouse button, as with a mouse.
    {0.78f, 0.55f, 1.00f, 0.78f, ZONE_FIRE, SDL_SCANCODE_UNKNOWN, "FIRE"},
    {0.78f, 0.78f, 1.00f, 1.00f, ZONE_KEY, SDL_SCANCODE_SPACE, "JUMP"},
    {0.56f, 0.78f, 0.78f, 1.00f, ZONE_KEY, SDL_SCANCODE_E, "USE"},
    {0.56f, 0.55f, 0.78f, 0.78f, ZONE_KEY, SDL_SCANCODE_R, "RELOAD"},
};

struct Touch
{
    SDL_FingerID id;
    const Zone *pZone; // nullptr: the look area
    float lastX, lastY; // normalized, for the look area
    bool menu;
};
std::vector<Touch> g_Touches;

// The events that the zones stand for, pushed at the start of the next frame. SDL must not hand an
// event to the queue while its own watch runs over the events of the queue.
std::vector<SDL_Event> g_Pending;

int g_Width = 0, g_Height = 0;
std::atomic<bool> g_ShowControls{false};

// The game asks the engine for a cursor in its menus (CursorMgr.cpp: SetCursorMode(CM_Hardware)) and
// turns it off in the game (CM_None). The engine keeps the request, and it is the only part of the game
// that this file can see: the engine is libmain.so and the game is a module that it loads. So a cursor
// mode other than CM_None means "a menu is up": the whole screen is the mouse there, and a press is a
// click. With CM_None the mouse is the view, as on a desktop.
// The engine hands its interfaces to the modules that ask for them: the holder below receives the
// ILTClient of the client manager once the engine registers it, which is the documented way to reach
// it from a file of libmain.so. g_pLTClient of iclientshell.h is a global of the original launcher and
// nothing in this tree sets it.
static ILTClient *s_pLTClient;
define_holder(ILTClient, s_pLTClient);

bool MenuHasCursor()
{
    ILTCursor *pCursor = s_pLTClient ? s_pLTClient->Cursor() : nullptr;
    if (!pCursor)
        return true; // before the engine is up: the first screen is a menu
    CursorMode eMode = CM_None;
    return pCursor->GetCursorMode(eMode) == LT_OK && eMode != CM_None;
}

const Zone *ZoneAt(float fx, float fy)
{
    for (const Zone &zone : g_Zones)
        if (fx >= zone.x0 && fx < zone.x1 && fy >= zone.y0 && fy < zone.y1)
            return &zone;
    return nullptr;
}

void QueueKey(SDL_Scancode scancode, bool bDown)
{
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = bDown ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.state = bDown ? SDL_PRESSED : SDL_RELEASED;
    e.key.keysym.scancode = scancode;
    e.key.keysym.sym = SDL_GetKeyFromScancode(scancode);
    e.key.repeat = 0;
    g_Pending.push_back(e);
}

void QueueMouseButton(bool bDown, float fx = 0, float fy = 0)
{
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = bDown ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.state = bDown ? SDL_PRESSED : SDL_RELEASED;
    e.button.clicks = 1;
    e.button.x = (int)(fx * g_Width);
    e.button.y = (int)(fy * g_Height);
    g_Pending.push_back(e);
}

// The position of a finger, in pixels of the window: the menus draw their cursor there.
void QueueMouseTo(float fx, float fy)
{
    if (g_Width <= 0 || g_Height <= 0)
        return;
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = SDL_MOUSEMOTION;
    e.motion.x = (int)(fx * g_Width);
    e.motion.y = (int)(fy * g_Height);
    g_Pending.push_back(e);
}

// The motion of a finger, in pixels: the game turns the view with the relative motion of the mouse.
void QueueMouseMotion(float dx, float dy)
{
    const int nX = (int)lroundf(dx), nY = (int)lroundf(dy);
    if (nX == 0 && nY == 0)
        return;
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = SDL_MOUSEMOTION;
    e.motion.xrel = nX;
    e.motion.yrel = nY;
    g_Pending.push_back(e);
}

void ReleaseTouch(const Touch &touch)
{
    if (touch.menu)
        QueueMouseButton(false, touch.lastX, touch.lastY);
    else if (touch.pZone && touch.pZone->kind == ZONE_KEY)
        QueueKey(touch.pZone->key, false);
    else if (touch.pZone && touch.pZone->kind == ZONE_FIRE)
        QueueMouseButton(false);
}

void HandleTouchEvent(const SDL_Event *pEvent)
{
    switch (pEvent->type)
    {
    case SDL_WINDOWEVENT:
        if (pEvent->window.event == SDL_WINDOWEVENT_FOCUS_LOST)
        {
            for (const Touch &touch : g_Touches) ReleaseTouch(touch);
            g_Touches.clear();
        }
        if (pEvent->window.event == SDL_WINDOWEVENT_SIZE_CHANGED || pEvent->window.event == SDL_WINDOWEVENT_RESIZED)
        {
            g_Width = pEvent->window.data1;
            g_Height = pEvent->window.data2;
        }
        break;

    case SDL_FINGERDOWN:
    {
        // The position is normalized to the window, 0..1.
        const float fx = pEvent->tfinger.x, fy = pEvent->tfinger.y;
        const bool bMenu = MenuHasCursor();
        // A menu takes any press as a click, as a mouse would: no zone is in the way of its buttons.
        const Zone *pZone = bMenu ? nullptr : ZoneAt(fx, fy);
        Touch touch{pEvent->tfinger.fingerId, pZone, fx, fy, bMenu};
        g_Touches.push_back(touch);
        if (bMenu)
        {
            QueueMouseTo(fx, fy);
            QueueMouseButton(true, fx, fy);
        }
        else if (pZone && pZone->kind == ZONE_KEY)
            QueueKey(pZone->key, true);
        else if (pZone && pZone->kind == ZONE_FIRE)
            QueueMouseButton(true);
        // With no zone, the finger is in the look area; its motion does the turning.
        break;
    }

    case SDL_FINGERMOTION:
    {
        for (Touch &touch : g_Touches)
        {
            if (touch.id != pEvent->tfinger.fingerId)
                continue;
            const bool bLook = (touch.pZone == nullptr || touch.pZone->kind == ZONE_LOOK);
            if (bLook)
            {
                if (touch.menu)
                    QueueMouseTo(pEvent->tfinger.x, pEvent->tfinger.y);
                else if (g_Width > 0 && g_Height > 0)
                {
                    // A finger that crosses the screen turns the view by the same amount on every
                    // device: the motion is in pixels of the screen.
                    QueueMouseMotion((pEvent->tfinger.x - touch.lastX) * g_Width,
                        (pEvent->tfinger.y - touch.lastY) * g_Height);
                }
                touch.lastX = pEvent->tfinger.x;
                touch.lastY = pEvent->tfinger.y;
            }
            break;
        }
        break;
    }

    case SDL_FINGERUP:
    {
        for (size_t i = 0; i < g_Touches.size(); ++i)
        {
            Touch &touch = g_Touches[i];
            if (touch.id != pEvent->tfinger.fingerId)
                continue;
            touch.lastX = pEvent->tfinger.x;
            touch.lastY = pEvent->tfinger.y;
            if (touch.menu) QueueMouseTo(touch.lastX, touch.lastY);
            ReleaseTouch(touch);
            g_Touches.erase(g_Touches.begin() + i);
            break;
        }
        break;
    }

    default:
        break;
    }

}
} // namespace

extern "C" void lt_android_touch_init()
{
    // SDL makes a mouse of every finger of its own: an absolute position on the press, and the left
    // button with it. Both would fight with the events of the zones, and a tap of a motion pad would
    // shoot. The overlay supplies what the game reads (see the top of this file).
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");

}

// Called at the top of CClientMgr::Update, before its SDL_PollEvent loop.
extern "C" void lt_android_touch_event(const SDL_Event *event)
{
    HandleTouchEvent(event);
}

extern "C" void lt_android_touch_update(SDL_Window *window)
{
    if (window) SDL_GetWindowSize(window, &g_Width, &g_Height);
    g_ShowControls.store(!MenuHasCursor(), std::memory_order_relaxed);
}

#if defined(__ANDROID__)
extern "C" JNIEXPORT jboolean JNICALL
Java_org_tron2_android_TronActivity_nativeShowControls(JNIEnv *, jclass)
{
    return g_ShowControls.load(std::memory_order_relaxed) ? JNI_TRUE : JNI_FALSE;
}
#endif

extern "C" void lt_android_touch_pump()
{
    for (const SDL_Event &e : g_Pending)
        SDL_PushEvent(const_cast<SDL_Event *>(&e));
    g_Pending.clear();
}
