#pragma once

// Keep the GPU sprite and CPU caster phases identical during comparisons.
// A negative setting follows ordinary map time.
extern cvar_t *r_vkSpriteTime;
static inline float VK_SpriteTime(float mapTime) {
    return r_vkSpriteTime && r_vkSpriteTime->value >= 0.0f ?
        r_vkSpriteTime->value : mapTime;
}
