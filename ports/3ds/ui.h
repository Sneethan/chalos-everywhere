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
    int count, pressed, slide;
    bool cancelled;
} Ui;
bool system_button(unsigned key, unsigned char mask[256]);
bool ui_load(const char *path);
void ui_render(Ui *ui, const App *a, uint16_t *top, uint16_t *bottom);
void ui_status(Ui *ui, Request request, const char *error, uint16_t *top, uint16_t *bottom);
bool ui_touch(Ui *ui, int x, int y, bool down, bool held, Button *release);
bool ui_action(App *a, Button button, Action *action);
#endif
