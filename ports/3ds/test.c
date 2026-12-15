#include "app.h"
#include "network.h"
#include "qr.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static App a;
static char data[3][4096];
static uint16_t frame[400*240];

static const char *read_data(int i, const char *path)
{
    FILE *f = fopen(path, "rb");
    assert(f);
    size_t n = fread(data[i], 1, sizeof data[i], f);
    assert(n && n < sizeof data[i] && !ferror(f));
    fclose(f);
    return data[i];
}

static const char *response;
static char error[ERROR_CAP];
static unsigned posts;

static bool mock(const char *url, const char *body, char *out, size_t cap,
                 char *message, size_t message_cap)
{
    if (body && !strcmp(url, a.config.checkout_url)) {
        assert(a.screen == SUBMIT && strstr(body, a.cart.location->id));
        ++posts;
    } else if (body) {
        assert(!strcmp(url, a.config.menu_url));
        assert(strcmp(url, a.config.checkout_url));
        assert(strstr(body, a.config.locations[a.cursor].id));
    } else assert(!strcmp(url, CH_CONFIG_URL));
    if (!response) {
        snprintf(message, message_cap, "DNS failed");
        return false;
    }
    assert(strlen(response) < cap);
    strcpy(out, response);
    return true;
}

static void press(Action action)
{
    if (action == ACCEPT && a.screen == LOCATION) {
        response = data[a.cursor+1];
        assert(live_menu(&a.menu, &a.config.locations[a.cursor], mock, error));
    }
    app_action(&a, action);
    if (a.screen != QR && a.screen != SUBMIT) assert(a.cursor < app_rows(&a));
}

static void select_row(size_t row)
{
    assert(row < app_rows(&a));
    while (a.cursor != row) press(DOWN);
    press(ACCEPT);
}

int main(void)
{
    assert(!live_config(&a.config, mock, error));
    assert(!strcmp(error, "DNS failed"));
    response = "invalid";
    assert(!live_config(&a.config, mock, error));
    response = read_data(0, "docs/live/config.json");
    assert(live_config(&a.config, mock, error));
    response = read_data(1, "docs/live/downtown.json");
    read_data(2, "docs/live/taraval.json");
    assert(live_menu(&a.menu, &a.config.locations[0], mock, error));
    response = NULL;
    assert(!live_menu(&a.menu, &a.config.locations[0], mock, error));
    assert(!a.menu.flavors.count && !a.menu.coffees.count);
    response = "{}";
    assert(!live_menu(&a.menu, &a.config.locations[0], mock, error));
    response = "bad";
    assert(!live_menu(&a.menu, &a.config.locations[0], mock, error));
    select_row(1);
    press(VIEW_CART);
    press(ACCEPT);
    assert(a.screen == MENU);
    select_row(0);
    select_row(1);
    select_row(15);
    press(BACK);
    assert(!a.picked && !a.draft.counts[15]);
    select_row(0); select_row(0); select_row(15);
    select_row(1); select_row(0); select_row(1);
    select_row(0); select_row(0);
    assert(!app_checked(&a, 0));
    select_row(2); select_row(4);
    select_row(2); select_row(1);
    assert(app_rows(&a) == 4 && !strcmp(app_label(&a, 0), "add avocado"));
    select_row(0); select_row(3);
    select_row(3); select_row(2);
    press(VIEW_CART);
    assert(a.cart.count == 4);
    press(UP);
    press(ACCEPT);
    assert(a.screen == CONFIRM && !a.cursor);
    press(ACCEPT);
    assert(a.screen == CART && posts == 0);
    press(ACCEPT);
    select_row(1);
    press(ACCEPT);
    press(BACK);
    assert(a.screen == SUBMIT && strstr(a.body, "Cold Brew - 16oz") &&
           strstr(a.body, "chalos") && strstr(a.body, "add avocado") &&
           strstr(a.body, "no cheese"));
    response = "{\"checkout_url\":\"https://square.link/u/EXAMPLE?ref=1&via=test\"}";
    app_checkout_done(&a, live_checkout(&a.config, a.body, a.link, mock, error));
    assert(a.screen == QR && !strcmp(a.link, "https://square.link/u/EXAMPLE?ref=1&via=test"));
    press(BACK);
    press(ACCEPT);
    assert(a.screen == QR && posts == 1);
    assert(draw_qr(frame, a.link));
    for (int y = 0; y < 240; ++y)
        for (int x = 0; x < 400; ++x)
            putchar(frame[x*240+239-y] ? 255 : 0);
    press(BACK);
    press(DOWN);
    press(REMOVE);
    assert(!a.link[0] && a.cart.count == 3 && a.cart.items[0].kind == CH_BURRITO);
    press(CHANGE);
    press(BACK);
    assert(a.cart.count == 3);
    press(CHANGE);
    select_row(1);
    assert(a.screen == LOCATION && !a.cart.count);
    select_row(0);
    select_row(3); select_row(2);
    press(VIEW_CART); press(ACCEPT); press(ACCEPT);
    select_row(1);
    assert(a.screen == SUBMIT && strstr(a.body, "Cold Brew - 12oz"));
    response = NULL;
    app_checkout_done(&a, live_checkout(&a.config, a.body, a.link, mock, error));
    assert(a.screen == CART && !a.link[0] && a.cart.count == 1 && posts == 2);
    press(ACCEPT);
    select_row(1);
    response = "{\"checkout_url\":\"https://square.link.invalid/u/EXAMPLE\"}";
    app_checkout_done(&a, live_checkout(&a.config, a.body, a.link, mock, error));
    assert(a.screen == CART && !a.link[0] && posts == 3);
    a.config.checkout_url[8] = 'x';
    assert(!live_checkout(&a.config, "{}", a.link, mock, error) && posts == 3);
    return 0;
}
