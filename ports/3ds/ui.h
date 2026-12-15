#ifndef UI_H
#define UI_H
#include "app.h"
#include <stdint.h>

typedef enum { CONFIG_REQUEST, MENU_REQUEST, CHECKOUT_REQUEST } Request;
typedef enum { NONE, ROW, PREV_PAGE, NEXT_PAGE, RETURN, CART_BUTTON, DELETE_ITEM,
               RETRY, EXIT_APP, PICKUP, FOCUS } Control;
typedef struct { int x,y,w,h; Control control; size_t row; } Button;
typedef struct {
    Button buttons[12];
    int count, pressed, slide, ring;
    bool cancelled;
    bool battery_known, charging;
    unsigned battery_level;
} Ui;
typedef struct {
    int direction;
    uint64_t repeat_at;
} CirclePad;
int ui_circle(CirclePad *pad, bool shelf, int x, int y, uint64_t now);
bool ui_load(const char *path);
void ui_render(Ui *ui, const App *a, uint16_t *top, uint16_t *bottom);
void ui_status(Ui *ui, Request request, const char *error, uint16_t *top, uint16_t *bottom);
bool ui_motion(Ui *ui, int from, uint64_t elapsed);
void ui_tiles(Ui *ui, const App *app, uint16_t *bottom);
void ui_loading(uint16_t *bottom, uint64_t elapsed);
bool ui_touch(Ui *ui, int x, int y, bool down, bool held, Button *release);
bool ui_action(App *a, Button button, Action *action);
#endif
