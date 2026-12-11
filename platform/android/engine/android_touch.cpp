// Touch controls for the Android build: an overlay of zones on top of the game picture, each of which
// presses a key or turns the view.
//
// The game binds commands to keys and to mouse motion, and the engine reads them through
// SDL_PollEvent in CClientMgr::Update. So this file needs no hooks in the game: an event watch sees
// every event before the queue and records the key and mouse events that the zones stand for, and
// lt_android_touch_pump() (called by CClientMgr::Update before it polls) pushes them. The client then
// handles them as it handles a keyboard and a mouse.
//
// The zones are placed in fractions of the window, because the game picture is scaled with its aspect
// and the letterbox bars do not matter to a thumb. A finger that starts on a zone takes it; a finger
// that starts anywhere else turns the view, so the whole screen works as the touchpad of a mouse.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include <SDL.h>

#if defined(__ANDROID__)
#include <android/log.h>
#else
#define ANDROID_LOG_INFO 4
#endif

namespace
{
enum ZoneKind
{
    ZONE_KEY,  // presses a key while the finger is down
    ZONE_FIRE, // presses the left mouse button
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
};
std::vector<Touch> g_Touches;

// The events that the zones stand for, pushed at the start of the next frame. SDL must not hand an
// event to the queue while its own watch runs over the events of the queue.
std::vector<SDL_Event> g_Pending;

int g_Width = 0, g_Height = 0;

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

void QueueMouseButton(bool bDown)
{
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = bDown ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.state = bDown ? SDL_PRESSED : SDL_RELEASED;
    e.button.clicks = 1;
    g_Pending.push_back(e);
}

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

int EventWatch(void *, SDL_Event *pEvent)
{
    switch (pEvent->type)
    {
    case SDL_WINDOWEVENT:
        if (pEvent->window.event == SDL_WINDOWEVENT_SIZE_CHANGED || pEvent->window.event == SDL_WINDOWEVENT_RESIZED)
        {
            g_Width = pEvent->window.data1;
            g_Height = pEvent->window.data2;
        }
        break;

    case SDL_FINGERDOWN:
    {
        // The position is normalized to the window, 0..1.
        const Zone *pZone = ZoneAt(pEvent->tfinger.x, pEvent->tfinger.y);
        Touch touch{pEvent->tfinger.fingerId, pZone, pEvent->tfinger.x, pEvent->tfinger.y};
        g_Touches.push_back(touch);
        if (pZone && pZone->kind == ZONE_KEY)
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
            if (bLook && g_Width > 0 && g_Height > 0)
            {
                // A finger that crosses the screen turns the view by the same amount on every
                // device: the motion is in pixels of the screen.
                QueueMouseMotion((pEvent->tfinger.x - touch.lastX) * g_Width,
                    (pEvent->tfinger.y - touch.lastY) * g_Height);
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
            if (touch.pZone && touch.pZone->kind == ZONE_KEY)
                QueueKey(touch.pZone->key, false);
            else if (touch.pZone && touch.pZone->kind == ZONE_FIRE)
                QueueMouseButton(false);
            g_Touches.erase(g_Touches.begin() + i);
            break;
        }
        break;
    }

    default:
        break;
    }
    // Never consumes the event: the client still gets the touch, which its menus can use.
    return 1;
}
} // namespace

extern "C" void lt_android_touch_init()
{
    SDL_AddEventWatch(EventWatch, nullptr);
}

// Called at the top of CClientMgr::Update, before its SDL_PollEvent loop.
extern "C" void lt_android_touch_pump()
{
    for (const SDL_Event &e : g_Pending)
        SDL_PushEvent(const_cast<SDL_Event *>(&e));
    g_Pending.clear();
}
