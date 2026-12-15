#ifndef APP_H
#define APP_H
#include "chalos.h"

typedef enum { LOCATION, MENU, PACK, FLAVOR, TYPE, SALSA, BURRITO_MOD,
               VERSION, SANDWICH_MOD, SIZE, CART, RESET, CONFIRM, SUBMIT, QR } Screen;
typedef enum { UP, DOWN, ACCEPT, BACK, VIEW_CART, REMOVE, CHANGE } Action;

typedef struct {
    Screen screen;
    size_t cursor, category, pack, picked, history[13];
    ch_config config;
    ch_menu menu;
    ch_kind shelf[4];
    size_t shelf_count;
    ch_cart cart;
    ch_item draft;
    const char *notice;
    char body[16384], link[CH_URL];
} App;

void app_checkout_done(App *a, bool success);
void app_action(App *a, Action action);
size_t app_rows(const App *a);
const char *app_label(const App *a, size_t row);
bool app_checked(const App *a, size_t row);
size_t app_modifier(const App *a, size_t row);
#endif
