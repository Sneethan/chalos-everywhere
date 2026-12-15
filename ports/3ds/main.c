#include <3ds.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <curl/curl.h>
#include "network.h"
#include "app.h"
#include "ui.h"

static App app;
static Ui ui;
static uint16_t top[400*240], bottom[320*240];
static Thread worker;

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

static void redraw(void)
{
    if (worker || failed) ui_status(&ui, request, failed ? error : NULL, top, bottom);
    else ui_render(&ui, &app, top, bottom);
    memcpy(gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL), top, sizeof top);
    memcpy(gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL), bottom, sizeof bottom);
    gfxFlushBuffers();
    gfxSwapBuffers();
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
    redraw();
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
    gfxInit(GSP_RGB565_OES, GSP_RGB565_OES, false);
    mounted = R_SUCCEEDED(romfsInit());
    if (!mounted || !ui_load("romfs:/ui.bin")) {
        consoleInit(GFX_BOTTOM, NULL);
        printf("Cannot load interface. START to exit.");
        while (aptMainLoop()) {
            hidScanInput();
            if (hidKeysDown() & KEY_START) break;
            gfxFlushBuffers();
            gfxSwapBuffers();
            gspWaitForVBlank();
        }
        if (mounted) romfsExit();
        gfxExit();
        return 1;
    }
    u64 allow_touch = 0, slide_start = 0;
    int slide_from = 0;
    start_request(CONFIG_REQUEST);
    while (aptMainLoop()) {
        gspWaitForVBlank();
        hidScanInput();
        u32 keys = hidKeysDown();
        if (keys & KEY_START) break;
        if (worker) {
            if (threadJoin(worker, 0) == 0) {
                threadFree(worker);
                worker = NULL;
                if (request == CHECKOUT_REQUEST) app_checkout_done(&app, success);
                failed = !success;
                if (success && request == MENU_REQUEST) app_action(&app, ACCEPT);
                redraw();
            }
            continue;
        }
        touchPosition pos = {0};
        bool held = (hidKeysHeld() & KEY_TOUCH) != 0;
        if (held) hidTouchRead(&pos);
        Button tap;
        bool down = (keys & KEY_TOUCH) && osGetTime() >= allow_touch;
        bool dirty = ui_touch(&ui, pos.px, pos.py, down, held, &tap);
        if (ui.pressed) {
            if (dirty) redraw();
            continue;
        }
        if (tap.control == EXIT_APP) break;
        if (failed) {
            if (request != CHECKOUT_REQUEST && ((keys & KEY_A) || tap.control == RETRY))
                start_request(request);
            else if (request != CONFIG_REQUEST && ((keys & KEY_B) || tap.control == RETURN)) {
                failed = false;
                redraw();
            } else if (dirty) redraw();
            continue;
        }
        size_t previous_row=app.cursor;
        bool was_menu=app.screen==MENU;
        Action action;
        bool dispatch = dirty ? ui_action(&app, tap, &action) : input(keys, &action);
        if (!dirty && app.screen==MENU && (keys & (KEY_DLEFT | KEY_DRIGHT))) {
            action = (keys & KEY_DLEFT) ? UP : DOWN;
            dispatch = true;
        }
        if (dispatch) {
            if (app.screen == LOCATION && action == ACCEPT) {
                start_request(MENU_REQUEST);
                continue;
            }
            Screen previous = app.screen;
            if (app.screen == MENU && (action == UP || action == DOWN)) {
                app.cursor = (app.cursor + (action == UP ? 3 : 1)) % 4;
                app.notice = NULL;
            } else app_action(&app, action);
            /* A double-tap must not carry through to a destructive confirmation. */
            if (app.screen != previous && (app.screen == CONFIRM || app.screen == RESET))
                allow_touch = osGetTime() + 350;
            if (app.screen == SUBMIT) {
                start_request(CHECKOUT_REQUEST);
                continue;
            }
            dirty = true;
        }
        if (was_menu && app.screen==MENU && app.cursor!=previous_row) {
            slide_from=((app.cursor+4-previous_row)%4==1)?81:-81;
            slide_start=osGetTime();
        }
        if (app.screen!=MENU) slide_from=ui.slide=0;
        if (slide_from) {
            u64 elapsed=osGetTime()-slide_start;
            int left=elapsed>=150?0:150-(int)elapsed;
            ui.slide=slide_from*left*left/22500;
            if (!ui.slide) slide_from=0;
            dirty=true;
        }
        if (dirty) redraw();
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
