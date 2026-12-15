#include "ui.h"
#include "feedback.h"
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
/* Locate each cap by its dark centre row, independent of label metrics.
 * Check a light letter inside it and a clean margin on either side. */
static void check_cap(Button b,int width)
{
    int x=b.x;
    int y=239-(b.y+16);
    while(x<b.x+b.w && (bottom[x*240+y]>>11)>16) ++x;
    assert(x>=b.x+5 && x+width<b.x+b.w-5);
    assert((bottom[(x+width-1)*240+y]>>11)<16);
    unsigned light=0;
    for(int i=4;i<width-4;i++)
        for(int j=-5;j<5;j++)
            if((bottom[(x+i)*240+y+j]>>11)>25) ++light;
    assert(light>=12);
}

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
static Effect tap(int x,int y)
{
    Screen before=a.screen;
    size_t row=a.cursor, count=a.cart.count;
    draw();
    Button b;
    assert(ui_touch(&ui,x,y,true,true,&b));
    draw();
    assert(ui_touch(&ui,0,0,false,false,&b));
    Action action;
    if(!ui_action(&a,b,&action))
        return focus_effect(before,row,a.cursor);
    app_action(&a,action);
    return action_effect(&a,before,row,count,action);
}
static void changed_menu(void)
{
    /* Category order differs, a required salsa list is missing, a new
       category is unknown, and the coffee options are reordered. */
    memset(&a.cart,0,sizeof a.cart);
    a.screen=LOCATION;
    a.cursor=0;
    assert(ch_parse_menu("{\"coffee\":{\"versions\":[\"Cold Brew - 16oz\",\"Cold Mocha\"]},"
                         "\"breakfast_burrito\":{\"types\":[\"regular\"]},\"new_kind\":{},"
                         "\"chicken_sandwich\":{\"versions\":[\"classic\"]}}",&a.menu));
    app_action(&a,ACCEPT);
    assert(app_rows(&a)==2 && a.shelf[0]==CH_SANDWICH);
    app_action(&a,DOWN);
    assert(!strcmp(app_label(&a,a.cursor),"Coffee"));
    draw();
    uint16_t cold=top[200*240+119];
    app_action(&a,ACCEPT);
    assert(a.screen==SIZE);
    draw();
    assert(top[200*240+119]==cold);
    app_action(&a,DOWN);
    draw();
    assert(top[200*240+119]!=cold);
    app_action(&a,UP);
    app_action(&a,ACCEPT);
    app_action(&a,VIEW_CART);
    draw();
    assert(a.cart.items[0].kind==CH_COFFEE);
    assert(ch_checkout_request(&a.cart,a.body,sizeof a.body) && strstr(a.body,"Cold Brew - 16oz"));
    memset(&a.cart,0,sizeof a.cart);
    a.screen=LOCATION;
    a.cursor=0;
    assert(ch_parse_menu("{\"coffee\":{\"versions\":[\"Cold Mocha\"]}}",&a.menu));
    app_action(&a,ACCEPT);
    draw();
    assert(app_rows(&a)==1 && ui.count==4);
    assert(top[200*240+119]!=cold);
    app_action(&a,BACK);
    assert(ch_parse_menu("{}",&a.menu));
    app_action(&a,ACCEPT);
    assert(a.screen==LOCATION && a.notice);
}

static void circle_test(void)
{
    CirclePad pad={0};
    assert(!ui_circle(&pad,true,35,120,0));
    assert(ui_circle(&pad,true,90,0,10)==1);
    assert(!ui_circle(&pad,true,54,0,100));
    assert(!ui_circle(&pad,true,100,0,369));
    assert(ui_circle(&pad,true,100,0,370)==1);
    assert(ui_circle(&pad,true,-90,0,380)==-1);
    assert(!ui_circle(&pad,true,0,0,390));
    assert(!ui_circle(&pad,false,120,10,410));
    assert(ui_circle(&pad,false,0,100,420)==-1);
    assert(ui_circle(&pad,false,0,-100,430)==1);
    assert(!ui_circle(&pad,false,0,0,920));
}

static void page_test(void)
{
    Action unused;
    size_t row=a.cursor;
    ui_action(&a,(Button){.control=PREV_PAGE},&unused);
    assert(a.cursor==(app_rows(&a)-1)/4*4);
    ui_action(&a,(Button){.control=NEXT_PAGE},&unused);
    assert(!a.cursor);
    a.cursor=row;
}

int main(int argc, char **argv)
{
    circle_test();
    assert(ui_load(argc>1?argv[1]:"ports/3ds/art/ui.bin"));
    assert(ch_parse_config(load("docs/live/config.json"),&a.config));
    assert(ch_parse_menu(load("docs/live/taraval.json"),&a.menu));
    ui.battery_known=true;
    ui.battery_level=4;
    capture();
    check_cap(ui.buttons[ui.count-2],52);
    /* Select must be an actual touch target, including on location lists. */
    assert(ui.buttons[ui.count-1].control==ROW);
    assert(ui.buttons[ui.count-1].row==a.cursor);
    tap(100,145);
    assert(a.screen==MENU);
    capture();
    for(int i=ui.count-3;i<ui.count;i++) check_cap(ui.buttons[i],20);
    for (int sign=-1;sign<=1;sign+=2) {
        int previous=81;
        for(unsigned ms=0;ms<=340;ms+=10) {
            assert(ui_motion(&ui,sign*81,ms)==(ms<330));
            assert(ui.slide*sign>=0 && ui.slide*sign<=previous);
            previous=ui.slide*sign;
            if(ms<210) assert(ui.ring<0);
            ui_tiles(&ui,&a,bottom);
            assert(ui.count<=12);
        }
        assert(!ui.slide && !ui.ring);
        uint16_t settled[320*240];
        memcpy(settled,bottom,sizeof bottom);
        draw();
        assert(!memcmp(settled,bottom,sizeof bottom));
    }
    ui.slide=0;
    for (int step=-243;step<=243;step+=27) {
        ui.slide=step;
        ui_tiles(&ui,&a,bottom);
        static uint16_t partial[320*240];
        memcpy(partial,bottom,sizeof bottom);
        draw();
        assert(!memcmp(partial,bottom,sizeof bottom));
    }
    ui.slide=0;
    assert(tap(241,147)==SFX_SHELF);
    assert(tap(79,147)==SFX_SHELF);
    assert(tap(160,146)==SFX_OPEN);
    tap(140,91);
    assert(a.screen==FLAVOR && a.pack==3);
    page_test();
    assert(tap(300,106)==SFX_MOVE);
    assert(a.cursor==4);
    assert(tap(100,52)==SFX_OPTION);
    capture();
    tap(50,219);
    assert(!a.picked);
    tap(100,52); tap(100,52); assert(tap(100,96)==SFX_ADD);
    tap(241,147);
    assert(a.screen==MENU && a.cursor==1);
    tap(160,219); tap(255,219); tap(255,219);
    assert(a.screen==BURRITO_MOD);
    page_test();
    assert(tap(100,52)==SFX_OPTION);
    capture();
    tap(301,90); tap(100,54);
    assert(a.cart.count==2);
    tap(242,219);
    assert(a.screen==CART);
    capture();
    check_cap(ui.buttons[ui.count-1],20);
    tap(110,92);
    assert(a.cursor==1 && a.screen==CART);
    assert(tap(247,220)==SFX_REMOVE);
    assert(a.cart.count==1);
    tap(112,147);
    assert(a.screen==CONFIRM);
    capture();
    Button b;
    assert(ui_touch(&ui,120,150,true,true,&b));
    assert(ui_touch(&ui,120,40,false,true,&b));
    assert(ui_touch(&ui,0,0,false,false,&b) && b.control==NONE);
    Action ignored;
    assert(!ui_action(&a,b,&ignored));
    assert(focus_effect(a.screen,a.cursor,a.cursor)==SFX_NONE);
    assert(a.screen==CONFIRM);
    assert(tap(50,220)==SFX_BACK);
    assert(a.screen==CART);
    tap(100,140); tap(100,140);
    assert(a.screen==SUBMIT);
    strcpy(a.link,"https://square.link/u/EXAMPLE");
    app_checkout_done(&a,true);
    capture();
    tap(146,218);
    assert(a.screen==CART);
    ui_status(&ui,MENU_REQUEST,NULL,top,bottom);
    assert(!ui.count);
    static uint16_t first[320*240];
    memcpy(first,bottom,sizeof bottom);
    ui_loading(bottom,240);
    assert(memcmp(first,bottom,sizeof bottom));
    ui_loading(bottom,1440);
    assert(!memcmp(first,bottom,sizeof bottom));
    ui_status(&ui,CHECKOUT_REQUEST,"Timed out",top,bottom);
    assert(ui.count==1 && ui.buttons[0].control==RETURN);
    ui_status(&ui,MENU_REQUEST,"DNS failed",top,bottom);
    assert(ui.count==2 && ui.buttons[1].control==RETRY);
    changed_menu();
    for (unsigned i=0;i<=5;i++) {
        ui.charging=i%2;
        ui.battery_level=i;
        draw();
    }
    ui.battery_known=false;
    draw();
    assert(top[374*240+229]==top[347*240+229]);
    return 0;
}
