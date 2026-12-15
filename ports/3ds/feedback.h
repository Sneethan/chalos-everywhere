#pragma once
#include "app.h"
#include "music.h"

static inline Effect focus_effect(Screen screen, size_t from, size_t to)
{
    if (from==to) return SFX_NONE;
    return screen==MENU ? SFX_SHELF : SFX_MOVE;
}

/* Compare committed changes so rejected presses and cancelled touches stay quiet. */
static inline Effect action_effect(const App *a, Screen before, size_t row,
                                   size_t count, Action action)
{
    if (a->cart.count>count) return SFX_ADD;
    if (a->cart.count<count) return SFX_REMOVE;
    if (a->notice) return SFX_ERROR;
    if (a->screen!=before) {
        if (a->screen==QR) return SFX_QR;
        if (action==BACK || action==CHANGE || (before==CONFIRM && a->screen==CART) || before==RESET)
            return SFX_BACK;
        return SFX_OPEN;
    }
    if (before==FLAVOR && action==BACK) return SFX_REMOVE;
    if (action==ACCEPT && (before==FLAVOR || before==BURRITO_MOD || before==SANDWICH_MOD))
        return SFX_OPTION;
    return focus_effect(before,row,a->cursor);
}
