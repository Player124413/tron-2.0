#pragma once
#include <cmath>

// Coordinates are measured in screen heights, so controls remain round on any aspect ratio.
namespace TouchLayout {
constexpr float stickX = 0.24f, stickY = 0.73f, stickRadius = 0.20f;
enum Action : unsigned { Forward=1, Back=2, Left=4, Right=8, Fire=16, Jump=32, Use=64, Reload=128 };
inline unsigned stick(float dx, float dy) {
    const float dead = 0.22f;
    unsigned result = 0;
    if (dx < -dead) result |= Left;
    if (dx > dead) result |= Right;
    if (dy < -dead) result |= Forward;
    if (dy > dead) result |= Back;
    return result;
}
inline bool circle(float x, float y, float cx, float cy, float radius) {
    return (x-cx)*(x-cx) + (y-cy)*(y-cy) <= radius*radius;
}
}
