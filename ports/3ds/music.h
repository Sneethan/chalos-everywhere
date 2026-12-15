#pragma once

typedef enum { LOADING, ORDERING, CHECKING_OUT, QUIET } Music;
void music_init(void);
void music_tick(Music scene);
void music_exit(void);

typedef enum {
    SFX_NONE,
#define EFFECT(name, id, peak, group) SFX_##name,
#include "effects.def"
#undef EFFECT
    SFX_COUNT
} Effect;

void play_effect(Effect effect);
