#include <3ds.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <curl/curl.h>
#include "network.h"
#include "app.h"
#include "qr.h"

static App app;
static PrintConsole top, bottom;
static Thread worker;
typedef enum { CONFIG_REQUEST, MENU_REQUEST, CHECKOUT_REQUEST } Request;
static Request request;
static bool success, failed, mounted;
static char error[ERROR_CAP];
static u32 *soc_buffer;

static void download(void *unused)
{
    (void)unused;
    if (request == CHECKOUT_REQUEST) {
        success = live_checkout(&app.config, app.body, app.link, fetch_https, error);
        return;
    }
    success = request == MENU_REQUEST ?
        live_menu(&app.menu, &app.config.locations[app.cursor], fetch_https, error) :
        live_config(&app.config, fetch_https, error);
}

static void status_screen(void)
{
    consoleSelect(&top);
    consoleClear();
    printf("\n  CHALOS EVERYWHERE          LIVE MENUS\n\n");
    printf("  %s %s\n", request == CHECKOUT_REQUEST ? "Square checkout" : request == MENU_REQUEST ? "Menu" : "Location list",
           failed ? "unavailable" : "loading...");
    if (failed && request == CHECKOUT_REQUEST)
        printf("\n  %.46s\n\n  A link may have been created.\n  No automatic retry. Your cart is saved\n  until you quit.\n", error);
    else if (failed) printf("\n  %.46s\n\n  Check internet access and the system clock.\n  In an emulator, check network permissions.\n", error);
    consoleSelect(&bottom);
    consoleClear();
    if (failed && request == CHECKOUT_REQUEST) printf("\n  B  Return to cart\n");
    else if (failed) printf("\n  A  Retry\n%s", request == MENU_REQUEST ? "  B  Choose another location\n" : "");
    printf("\n  START  Quit\n");
}

static void start_request(Request next)
{
    request = next;
    success = false;
    failed = true;
    if (!mounted) mounted = R_SUCCEEDED(romfsInit());
    if (!mounted) { strcpy(error, "Cannot mount TLS data"); goto show; }
    if (!soc_buffer) {
        soc_buffer = memalign(0x1000, 0x100000);
        if (!soc_buffer) { strcpy(error, "Insufficient memory"); goto show; }
        Result result = socInit(soc_buffer, 0x100000);
        if (R_FAILED(result)) {
            free(soc_buffer);
            soc_buffer = NULL;
            snprintf(error, sizeof error, "Socket service unavailable (%08lX)", (unsigned long)(u32)result);
            goto show;
        }
        if (curl_global_init(CURL_GLOBAL_DEFAULT)) {
            socExit();
            free(soc_buffer);
            soc_buffer = NULL;
            strcpy(error, "HTTPS initialization failed");
            goto show;
        }
    }
    worker = threadCreate(download, NULL, 128*1024, 0x30, -2, false);
    if (!worker) strcpy(error, "Cannot start network worker");
    else failed = false;
show:
    if (failed && request == CHECKOUT_REQUEST) app_checkout_done(&app, false);
    status_screen();
}

static void item_details(const ch_item *d, const ch_menu *m)
{
    const ch_options *mods = &m->burrito_mods;
    switch (d->kind) {
    case CH_EMPANADAS:
        for (size_t i = 0; i < m->flavors.count; ++i)
            if (d->counts[i]) printf("  %u x %s\n", d->counts[i], m->flavors.values[i]);
        return;
    case CH_BURRITO:
        printf("  %s, %s salsa\n", m->types.values[d->choice], m->salsas.values[d->salsa]);
        break;
    case CH_SANDWICH:
        printf("  %s\n", m->sandwiches.values[d->choice]);
        mods = &m->sandwich_mods;
        break;
    case CH_COFFEE: printf("  %s\n", m->coffees.values[d->choice]); return;
    }
    for (size_t i = 0; i < d->mod_count; ++i)
        printf("  + %s\n", mods->values[d->mods[i]]);
}

static void render(const App *a)
{
    static const char *titles[] = {
        "Pickup location", "Menu", "Pack size", "Pick each flavor",
        "Burrito", "Salsa", "Extras", "Sandwich", "Extras", "Coffee",
        "Cart", "Change location?", "Confirm checkout", "Creating link", "Square checkout"
    };
    consoleSelect(&top);
    consoleClear();
    bool qr_ok = true;
    if (a->screen == QR) qr_ok = draw_qr(top.frameBuffer, a->link);
    else {
        printf("\n  CHALOS EVERYWHERE              LIVE MENU\n\n");
        if (a->cart.location)
            printf("  %s\n  Cart lines: %zu\n\n", a->cart.location->name, a->cart.count);
        if (a->screen == CART && a->cursor < a->cart.count) {
            printf("  %s\n\n", app_label(a, a->cursor));
            item_details(&a->cart.items[a->cursor], a->cart.menu);
        } else if (a->screen == FLAVOR) {
            printf("  Picked %zu of %zu\n\n", a->picked, a->pack);
            item_details(&a->draft, a->cart.menu);
        } else if (a->screen == BURRITO_MOD || a->screen == SANDWICH_MOD)
            item_details(&a->draft, a->cart.menu);
        else if (a->screen == RESET) printf("  Changing location clears your cart.\n");
        else if (a->screen == LOCATION) printf("  Select a location to load its live menu.\n");
        else if (a->screen == CONFIRM)
            printf("  Send this cart to Chalos?\n  Square may create a draft order.\n  Review the total and pay on your phone.\n");
        else printf("  Review your cart before checkout.\n");
    }

    consoleSelect(&bottom);
    consoleClear();
    printf("\n  %s\n\n", titles[a->screen]);
    if (a->screen == QR) {
        printf("  %s\n\n  Check pickup and total on Square.\n  Payment status is not tracked.\n\n  B  Return to cart\n",
               qr_ok ? "Scan with your phone to pay" : "QR encoding failed");
        return;
    }
    size_t n = app_rows(a), first = a->cursor / 16 * 16;
    for (size_t i = first; i < n && i < first+16; ++i) {
        printf("%s ", i == a->cursor ? ">" : " ");
        if ((a->screen == BURRITO_MOD || a->screen == SANDWICH_MOD) && i+1 < n)
            printf("[%c] ", app_checked(a, i) ? 'x' : ' ');
        if (a->screen == CART && i < a->cart.count) printf("%2zu. ", i+1);
        printf("%.30s\n", app_label(a, i));
    }
    printf("\n  %zu / %zu    D-pad moves\n", a->cursor+1, n);
    if (a->screen == CART) printf("  Y Remove   A Checkout / Select\n");
    else if (a->screen == MENU) printf("  X View cart\n");
    if (a->screen == CART || a->screen == MENU) printf("  SELECT Change location\n");
    printf("  A Choose   B Back   START Quit\n");
    if (a->notice) printf("\n  %s\n", a->notice);
}

static bool input(u32 keys, Action *action)
{
    if (keys & KEY_B) *action = BACK;
    else if (keys & KEY_A) *action = ACCEPT;
    else if (keys & KEY_X) *action = VIEW_CART;
    else if (keys & KEY_Y) *action = REMOVE;
    else if (keys & KEY_SELECT) *action = CHANGE;
    else if (keys & KEY_DUP) *action = UP;
    else if (keys & KEY_DDOWN) *action = DOWN;
    else return false;
    return true;
}

int main(void)
{
    gfxInitDefault();
    consoleInit(GFX_TOP, &top);
    consoleInit(GFX_BOTTOM, &bottom);
    start_request(CONFIG_REQUEST);
    while (aptMainLoop()) {
        hidScanInput();
        u32 keys = hidKeysDown();
        if (keys & KEY_START) break;
        if (worker) {
            if (threadJoin(worker, 0) == 0) {
                threadFree(worker);
                worker = NULL;
                if (request == CHECKOUT_REQUEST) app_checkout_done(&app, success);
                failed = !success;
                if (failed) status_screen();
                else {
                    if (request == MENU_REQUEST) app_action(&app, ACCEPT);
                    render(&app);
                }
            }
        } else if (failed) {
            if (request != CHECKOUT_REQUEST && (keys & KEY_A)) start_request(request);
            else if (request != CONFIG_REQUEST && (keys & KEY_B)) {
                failed = false;
                render(&app);
            }
        } else {
            Action action;
            if (input(keys, &action)) {
                if (app.screen == LOCATION && action == ACCEPT) start_request(MENU_REQUEST);
                else {
                    app_action(&app, action);
                    if (app.screen == SUBMIT) start_request(CHECKOUT_REQUEST);
                    else render(&app);
                }
            }
        }
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
    if (worker) {
        threadJoin(worker, U64_MAX);
        threadFree(worker);
    }
    if (soc_buffer) {
        curl_global_cleanup();
        socExit();
        free(soc_buffer);
    }
    if (mounted) romfsExit();
    gfxExit();
    return 0;
}
