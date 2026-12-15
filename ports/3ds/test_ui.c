#include "ui.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static App a;
static Ui ui;
static uint16_t top[400*240], bottom[320*240];
static char data[8192];

static char *load(const char *path)
{
    FILE *f=fopen(path,"rb");
    assert(f);
    size_t n=fread(data,1,sizeof data,f);
    assert(n<sizeof data);
    fclose(f);
    data[n]=0;
    return data;
}

static void draw(void) { ui_render(&ui,&a,top,bottom); }
static void capture(void)
{
    draw();
    for(int y=0;y<488;y++) for(int x=0;x<400;x++) {
        uint16_t c=0x2104;
        if(y<240) c=top[x*240+239-y];
        else if(y>=248 && x>=40 && x<360) c=bottom[(x-40)*240+487-y];
        putchar((c>>11)*255/31);
        putchar(((c>>5)&63)*255/63);
        putchar((c&31)*255/31);
    }
}
static void tap(int x,int y)
{
    draw();
    Button b;
    assert(ui_touch(&ui,x,y,true,true,&b));
    draw();
    assert(ui_touch(&ui,0,0,false,false,&b));
    Action action;
    if(ui_action(&a,b,&action)) app_action(&a,action);
}
int main(int argc, char **argv)
{
    assert(ui_load(argc>1?argv[1]:"ports/3ds/art/ui.bin"));
    assert(ch_parse_config(load("docs/live/config.json"),&a.config));
    assert(ch_parse_menu(load("docs/live/taraval.json"),&a.menu));
    capture();
    tap(100,145);
    assert(a.screen==MENU);
    capture();
    for (int x=-81;x<=81;x+=9) {
        ui.slide=x;
        draw();
    }
    ui.slide=0;
    tap(160,146);
    tap(140,91);
    assert(a.screen==FLAVOR && a.pack==3);
    tap(300,106);
    assert(a.cursor==4);
    tap(100,52);
    capture();
    tap(50,219);
    assert(!a.picked);
    tap(100,52); tap(100,52); tap(100,96);
    tap(241,147);
    assert(a.screen==MENU && a.cursor==1);
    tap(160,146); tap(100,66); tap(100,68);
    assert(a.screen==BURRITO_MOD);
    tap(100,52);
    capture();
    tap(301,90); tap(100,54);
    assert(a.cart.count==2);
    tap(242,219);
    assert(a.screen==CART);
    capture();
    tap(110,92);
    assert(a.cursor==1 && a.screen==CART);
    tap(247,220);
    assert(a.cart.count==1);
    tap(112,147);
    assert(a.screen==CONFIRM);
    capture();
    Button b;
    assert(ui_touch(&ui,120,150,true,true,&b));
    assert(ui_touch(&ui,120,40,false,true,&b));
    assert(ui_touch(&ui,0,0,false,false,&b) && b.control==NONE);
    assert(a.screen==CONFIRM);
    tap(50,220);
    assert(a.screen==CART);
    tap(100,140); tap(100,140);
    assert(a.screen==SUBMIT);
    strcpy(a.link,"https://square.link/u/EXAMPLE");
    app_checkout_done(&a,true);
    capture();
    tap(146,218);
    assert(a.screen==CART);
    ui_status(&ui,CHECKOUT_REQUEST,"Timed out",top,bottom);
    assert(ui.count==1 && ui.buttons[0].control==RETURN);
    ui_status(&ui,MENU_REQUEST,"DNS failed",top,bottom);
    assert(ui.count==2 && ui.buttons[1].control==RETRY);
    return 0;
}
