#include <3ds.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <curl/curl.h>
#include "network.h"
#include "app.h"
#include "ui.h"
#include "music.h"
#include "feedback.h"

static App app;
static Ui ui;
static uint16_t top[400*240], bottom[320*240];
static Thread worker;

static Request request;
static bool success, failed, mounted;
static char error[ERROR_CAP];
static u32 *soc_buffer;

static bool read_battery(void)
{
    u8 level=0, charging=0;
    bool known=R_SUCCEEDED(PTMU_GetBatteryLevel(&level)) && level<=5;
    bool active=known && R_SUCCEEDED(PTMU_GetBatteryChargeState(&charging)) && charging;
    bool changed=ui.battery_known!=known || ui.battery_level!=level || ui.charging!=active;
    ui.battery_known=known;
    ui.battery_level=level;
    ui.charging=active;
    return changed;
}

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

/* The LCD is column-major. Slide cached pixels, keeping touch controls
 * stationary and avoiding another font/photo raster pass on each frame. */
static uint16_t outgoing[320*240];
static int direction;
static u64 began, request_start, last_frame;

static void present(void)
{
    memcpy(gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL), top, sizeof top);
    uint16_t *dst=(uint16_t *)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
    u64 elapsed=osGetTime()-began;
    int left=elapsed>=155 ? 0 : 155-(int)elapsed;
    int shift=direction*320*left*left/24025;
    if (!shift) {
        direction=0;
        memcpy(dst,bottom,sizeof bottom);
    } else {
        for (int x=0;x<320;x++) {
            int src=x-shift;
            const uint16_t *col=(unsigned)src<320 ? bottom+src*240 :
                outgoing+((src+320)%320)*240;
            memcpy(dst+x*240,bottom+x*240,42*2);
            memcpy(dst+x*240+42,col+42,198*2);
        }
    }
    gfxFlushBuffers();
    gfxSwapBuffers();
}

static void redraw(void)
{
    direction=0;
    if (worker || failed) ui_status(&ui, request, failed ? error : NULL, top, bottom);
    else ui_render(&ui, &app, top, bottom);
    present();
}

static void transition(bool back)
{
    memcpy(outgoing,bottom,sizeof bottom);
    ui_render(&ui,&app,top,bottom);
    direction=back ? -1 : 1;
    began=osGetTime();
    present();
}

static void start_request(Request next)
{
    request_start=last_frame=osGetTime();
    request = next;
    if (next!=CONFIG_REQUEST) play_effect(SFX_OPEN);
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
    if (failed) play_effect(SFX_ERROR);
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
    bool update_title=false;
    CirclePad pad={0};
    bool power=R_SUCCEEDED(ptmuInit());
    if (power) read_battery();
    u64 last_power=osGetTime();
    music_init();
    start_request(CONFIG_REQUEST);
    while (aptMainLoop()) {
        gspWaitForVBlank();
        hidScanInput();
        u32 keys = hidKeysDown();
        if (keys & KEY_START) break;
        music_tick(app.screen==QR ? QUIET :
                   app.screen==CONFIRM || app.screen==SUBMIT ? CHECKING_OUT :
                   app.screen==LOCATION && !(worker && request==MENU_REQUEST) ? LOADING : ORDERING);
        if (power && osGetTime()-last_power>=10000) {
            last_power=osGetTime();
            if (read_battery()) redraw();
        }
        if (worker) {
            if (threadJoin(worker, 0) == 0) {
                threadFree(worker);
                worker = NULL;
                if (request == CHECKOUT_REQUEST) app_checkout_done(&app, success);
                failed = !success;
                if (success && request == MENU_REQUEST) app_action(&app, ACCEPT);
                if (failed || (request==MENU_REQUEST && app.screen==LOCATION))
                    play_effect(SFX_ERROR);
                else if (request==CHECKOUT_REQUEST && app.screen==QR)
                    play_effect(SFX_QR);
                redraw();
            } else if (osGetTime()-last_frame>=33) {
                last_frame=osGetTime();
                ui_loading(bottom,last_frame-request_start);
                present();
            }
            continue;
        }
        touchPosition pos = {0};
        bool held = (hidKeysHeld() & KEY_TOUCH) != 0;
        if (held) hidTouchRead(&pos);
        Button tap;
        bool down = (keys & KEY_TOUCH) && osGetTime() >= allow_touch;
        bool dirty = ui_touch(&ui, pos.px, pos.py, down, held, &tap);
        if (direction && held && pos.py<198) { ui.pressed=0; redraw(); continue; }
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
                play_effect(SFX_BACK);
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
        if (!dirty && !dispatch && !held) {
            u32 shoulder=keys & (KEY_L | KEY_R);
            if (shoulder && shoulder!=(KEY_L | KEY_R) && app_rows(&app)>4) {
                Button page={.control=shoulder==KEY_L ? PREV_PAGE : NEXT_PAGE};
                ui_action(&app,page,&action);
                dirty=true;
            } else {
                circlePosition stick;
                hidCircleRead(&stick);
                int step=ui_circle(&pad,was_menu,stick.dx,stick.dy,osGetTime());
                if (step && app_rows(&app)>1) {
                    action=step<0 ? UP : DOWN;
                    dispatch=true;
                }
            }
        }
        if (dispatch) {
            if (app.screen == LOCATION && action == ACCEPT) {
                start_request(MENU_REQUEST);
                continue;
            }
            Screen previous = app.screen;
            size_t old_count=app.cart.count;
            app_action(&app, action);
            if (app.screen!=SUBMIT)
                play_effect(action_effect(&app,previous,previous_row,old_count,action));
            /* A double-tap must not carry through to a destructive confirmation. */
            if (app.screen != previous && (app.screen == CONFIRM || app.screen == RESET))
                allow_touch = osGetTime() + 350;
            if (app.screen == SUBMIT) {
                start_request(CHECKOUT_REQUEST);
                continue;
            }
            if (app.screen!=previous) {
                slide_from=ui.slide=ui.ring=0;
                transition(action==BACK || action==CHANGE || app.screen==MENU);
                continue;
            }
            dirty = true;
        }
        if (!dispatch && previous_row!=app.cursor)
            play_effect(focus_effect(app.screen,previous_row,app.cursor));
        if (was_menu && app.screen==MENU && app.cursor!=previous_row) {
            int step=dispatch ? (action==UP ? -1 : 1) : (tap.x+tap.w/2-160-ui.slide)/81;
            /* Retarget from the visible position, even on quick reversals. */
            slide_from=step*81+ui.slide;
            if (slide_from>243) slide_from=243;
            if (slide_from< -243) slide_from=-243;
            if (!slide_from) ui.ring=ui.slide=0;
            slide_start=osGetTime();
            direction=0;
            update_title=true;
        }
        if (slide_from) {
            u64 elapsed=osGetTime()-slide_start;
            int old_slide=ui.slide, old_ring=ui.ring;
            bool moving=ui_motion(&ui,slide_from,elapsed);
            if ((update_title && elapsed>=105) || (dirty && !dispatch)) {
                redraw();
                update_title=false;
            } else if (dirty || old_slide!=ui.slide || old_ring!=ui.ring) {
                ui_tiles(&ui,&app,bottom);
                present();
            }
            if (!moving) slide_from=0;
            continue;
        }
        if (dirty) redraw();
        else if (direction) present();
    }
    music_exit();
    if (worker) {
        threadJoin(worker, U64_MAX);
        threadFree(worker);
    }
    if (power) ptmuExit();
    if (soc_buffer) {
        curl_global_cleanup();
        socExit();
        free(soc_buffer);
    }
    if (mounted) romfsExit();
    gfxExit();
    return 0;
}
