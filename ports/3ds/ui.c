#include "ui.h"
#include "qr.h"
#include <stdio.h>
#include <string.h>

typedef unsigned Color;
enum { WHITE=0xffffff, INK=0x45433f, MUTED=0x625b4e, ORANGE=0xf28b1b,
       TEAL=0xe78316, BROWN=0x87470b, BLUE=0x554a35 };
typedef struct { unsigned char advance, pixels[32*32]; } Glyph;
typedef struct { unsigned char banner[400*170*3], thumb[80*80*3]; } Icon;
static struct { Glyph glyphs[4][95]; Icon icons[6]; } art;
static unsigned char keys[4][256];
static bool native[4];
static uint16_t *frame;
static int width;

bool ui_load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    bool ok = fread(&art, 1, sizeof art, f) == sizeof art && fgetc(f) == EOF;
    fclose(f);
    for(unsigned k=0;k<4;k++) native[k]=system_button(k,keys[k]);
    return ok;
}

static Color mix(Color a, Color b, unsigned t)
{
    unsigned s = 256-t;
    return ((((a&0xff00ff)*s+(b&0xff00ff)*t)>>8)&0xff00ff) |
           ((((a&0xff00)*s+(b&0xff00)*t)>>8)&0xff00);
}
static void dot(int x,int y,Color c,int alpha)
{
    if ((unsigned)x >= (unsigned)width || (unsigned)y >= 240 || !alpha) return;
    uint16_t *p = frame + x*240+239-y;
    if (alpha < 255)
        c = mix(((*p&0xf800)<<8)|((*p&0x7e0)<<5)|((*p&31)<<3), c, alpha);
    *p = ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31);
}

/* Rounded gradients with a one-pixel antialiased edge. */
static void box(int x,int y,int w,int h,int r,Color c,Color d)
{
    for (int j=0;j<h;j++) {
        int dy = j<r ? r-j : j>=h-r ? j-h+r+1 : 0;
        Color shade = mix(c,d,j*256/h);
        for (int i=0;i<w;i++) {
            int dx = i<r ? r-i : i>=w-r ? i-w+r+1 : 0;
            int dist = dx*dx+dy*dy-r*r;
            if (dist<=0) dot(x+i,y+j,shade,255);
            else if (dist<2*r) dot(x+i,y+j,shade,255-dist*255/(2*r));
        }
    }
}
static void photo(int id,int left,int top,int size)
{
    const unsigned char *src=size?art.icons[id].thumb:art.icons[id].banner;
    int w=size?size:400, h=size?size:170;
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
        int offset=size?(y*80/size)*80+x*80/size:y*400+x;
        const unsigned char *p=src+offset*3;
        dot(left+x,top+y,(p[0]<<16)|(p[1]<<8)|p[2],255);
    }
}
static const Glyph *glyph(int f, unsigned char ch)
{
    return &art.glyphs[f][(ch>=32 && ch<127 ? ch : '?')-32];
}
static int measure(int f,const char *s)
{
    int w=0;
    while (*s) w+=glyph(f,*s++)->advance;
    return w;
}
static void text(int center,int y,int max,int f,Color color,const char *s)
{
    while (f && measure(f,s)>max) --f;
    int w=measure(f,s), x=center-(w>max?max:w)/2;
    int end=center+max/2;
    while (*s) {
        const Glyph *g=glyph(f,*s++);
        if (x+g->advance>end) break;
        for (int j=0;j<32;j++) for (int i=0;i<g->advance+4;i++)
            dot(x+i-2,y-16+j,color,g->pixels[j*32+i]);
        x+=g->advance;
    }
}
static void background(uint16_t *pixels,int w)
{
    frame=pixels;
    width=w;
    box(0,0,w,240,0,0xfffce6,0xf1eab3);
}
static void header(const char *label)
{
    box(0,0,width,32,0,0xfaf9ef,0xe8e5cf);
    box(0,31,width,2,0,0xbebaa0,0xeae6c3);
    box(-14,-14,47,44,14,0xffbd58,0xee8213);
    for(int j=0;j<3;j++) {
        box(6,7+j*6,3,3,0,WHITE,WHITE);
        box(11,7+j*6,13,3,0,WHITE,WHITE);
    }
    text(171,15,262,2,INK,label);
}
static void prompt(int cx,int cy,int max,const char *key,const char *label)
{
    int kw=!strcmp(key,"START")?48:17;
    int f=measure(1,label)+kw+6>max?0:1;
    int w=measure(f,label);
    int x=cx-(kw+w+5)/2;
    const char *letters="ABXY";
    const char *k=strchr(letters,key[0]);
    if(k && native[k-letters]) {
        for(int j=0;j<256;j++) dot(x+j%16,cy-8+j/16,INK,keys[k-letters][j]);
    } else {
        box(x,cy-8,kw,17,8,0x696861,0x403f3c);
        text(x+kw/2,cy,kw,0,WHITE,key);
    }
    text(x+kw+5+w/2,cy,max-kw-3,f,INK,label);
}
static const char *title(const App *a)
{
    static const char *const names[]={"Choose a pickup location","Menu","Pack size","Choose flavors",
        "Choose a burrito","Choose a salsa","Burrito extras","Choose a sandwich","Sandwich extras",
        "Choose a coffee","Your cart","Change location?","Square checkout","Please wait","Square checkout"};
    return names[a->screen];
}

static void details(const App *a,const ch_item *d,const char *label)
{
    const ch_menu *m=a->cart.menu;
    box(14,64,121,121,6,WHITE,0xdcd8bc);
    photo(d->kind==CH_COFFEE && strstr(m->coffees.values[d->choice],"Cold")?4:(int)d->kind,19,69,111);
    text(264,51,254,2,BROWN,label);
    box(164,67,200,1,0,0xf3c993,0xf3c993);
    const ch_options *mods=&m->burrito_mods;
    int y=87;
    if (d->kind==CH_EMPANADAS) {
        int line=0, kinds=0;
        for(size_t i=0;i<m->flavors.count;i++) if(d->counts[i]) kinds++;
        int step=kinds<=8?19:12;
        for(size_t i=0;i<m->flavors.count;i++) if(d->counts[i]) {
            char buf[100];
            snprintf(buf,sizeof buf,"%u x %s",d->counts[i],m->flavors.values[i]);
            text(264,79+line++*step,258,kinds<=8?1:0,INK,buf);
        }
        return;
    }
    if (d->kind==CH_COFFEE) { text(260,y,250,1,INK,m->coffees.values[d->choice]); return; }
    if (d->kind==CH_SANDWICH) {
        text(260,y,250,1,INK,m->sandwiches.values[d->choice]);
        mods=&m->sandwich_mods;
    } else {
        char buf[180];
        snprintf(buf,sizeof buf,"%s, %s salsa",m->types.values[d->choice],m->salsas.values[d->salsa]);
        text(260,y,250,1,INK,buf);
    }
    for(size_t i=0;i<d->mod_count && i<8;i++)
        text(260,y+20+(int)i*17,250,1,BLUE,mods->values[d->mods[i]]);
}

/* A held stylus previews a choice without changing the committed selection. */
static void preview(const App *a,size_t i)
{
    if (a->screen==QR) {
        box(0,0,400,240,0,WHITE,WHITE);
        if (!draw_qr(frame,a->link)) text(200,120,360,2,INK,"Unable to display QR");
        return;
    }
    char info[150]="";
    const char *label=app_label(a,i);
    const char *place=a->cart.location ? a->cart.location->name : "Chalos";
    if ((a->screen==CART && i<a->cart.count) || a->screen==BURRITO_MOD || a->screen==SANDWICH_MOD) {
        header(place);
        if(a->screen==CART) details(a,&a->cart.items[i],label);
        else details(a,&a->draft,title(a));
        return;
    }
    if(a->screen==RESET || a->screen==CONFIRM || a->screen==CART ||
       (a->screen==MENU && i==4)) {
        header(title(a));
        text(200,74,375,3,INK,a->screen==RESET || a->screen==CONFIRM?place:label);
        snprintf(info,sizeof info,"%zu cart line%s",a->cart.count,a->cart.count==1?"":"s");
        text(200,108,368,2,MUTED,info);
        if(a->screen==RESET) text(200,146,368,1,BROWN,"Changing location clears your cart.");
        else if(a->screen==CONFIRM) {
            text(200,149,380,1,BROWN,"Send this cart to Chalos for a payment link?");
            text(200,177,380,1,INK,"Review the total on your phone before paying.");
        }
        return;
    }
    int id=a->screen==LOCATION?5:a->screen==MENU?(int)i:(int)a->category;
    if(a->screen==SIZE && strstr(label,"Cold")) id=4;
    if(a->screen==PACK && i==3) id=5;
    box(0,0,400,21,0,0xfdfdfa,0xe6e6e3);
    box(0,20,400,2,0,0xb7b5aa,0xfaf9ee);
    box(5,3,67,15,4,0x4388b3,0x236589);
    text(38,10,62,0,WHITE,"Pickup");
    text(227,10,300,0,INK,place);
    box(0,22,400,24,0,0xe9e7d9,0xfaf9ec);
    text(200,33,390,2,INK,label);
    photo(id,0,46,0);
    box(0,216,400,24,0,0xfffdf4,0xe4e0cc);
    if(a->screen==LOCATION) {
        const ch_day *d=a->config.locations[i].days;
        bool same=d[0].count==1;
        for(int j=1;j<5;j++)
            if(d[j].count!=1 || d[j].windows[0].start!=d[0].windows[0].start ||
               d[j].windows[0].end!=d[0].windows[0].end) same=false;
        if(same && d[5].count<=1 && !d[6].count) {
            ch_window w=d[0].windows[0], sat=d[5].windows[0];
            char weekend[60]="Weekends closed";
            if(d[5].count) snprintf(weekend,sizeof weekend,"Sat %02d:%02d-%02d:%02d   Sun closed",
                sat.start/60,sat.start%60,sat.end/60,sat.end%60);
            snprintf(info,sizeof info,"Mon-Fri %02d:%02d-%02d:%02d    %s",
                     w.start/60,w.start%60,w.end/60,w.end%60,weekend);
        } else strcpy(info,"San Francisco, CA");
    } else if(a->screen==FLAVOR)
        snprintf(info,sizeof info,"%zu of %zu picked    /    %u of this flavor",a->picked,a->pack,a->draft.counts[i]);
    else snprintf(info,sizeof info,"Cart: %zu item%s",a->cart.count,a->cart.count==1?"":"s");
    text(200,227,390,1,INK,a->notice && i==a->cursor?a->notice:info);
}

static int button(Ui *u,Control control,size_t row,int x,int y,int w,int h,bool focus)
{
    int index=u->count++;
    u->buttons[index]=(Button){x,y,w,h,control,row};
    bool down=u->pressed==index+1 && !u->cancelled;
    if(focus) {
        box(x-3,y-3,w+6,h+7,11,0xffb633,0xee7d0d);
        box(x-1,y-1,w+2,h+3,9,WHITE,0xffdd8a);
    }
    if(!down) box(x,y+2,w,h,8,0xb6bdb8,0xa7aca7);
    if(down) y+=2;
    box(x,y,w,h,8,down?TEAL:0xb8bbb7,focus?0xf29727:0x999f9b);
    box(x+1,y+1,w-2,h-2,7,down?0xf1b14a:WHITE,down?0xffedb1:focus?0xffefbf:0xe1e5df);
    if(!down) box(x+4,y+2,w-8,2,1,WHITE,WHITE);
    return y+h/2;
}
static void nav(Ui *u,Control c,int x,int w,const char *key,const char *label)
{
    int mid=button(u,c,0,x,204,w,31,false);
    prompt(x+w/2,mid,w-6,key,label);
}
static void footer(void)
{
    box(0,198,320,1,0,0xd5ce9a,0xd5ce9a);
}
static void arrow(int x,int y,int sign)
{
    for(int i=0;i<6;++i) {
        box(x+sign*i,y+i-5,3,2,0,TEAL,TEAL);
        box(x+sign*i,y+5-i,3,2,0,TEAL,TEAL);
    }
}

/* The selected box stays centered. Neighbours move focus, the centre opens. */
static void shelf(Ui *u,const App *a,size_t focus)
{
    const ch_menu *m=a->cart.menu;
    size_t counts[]={m->flavors.count,m->types.count,m->sandwiches.count,m->coffees.count};
    const char *units[]={"flavors","types","versions","sizes"};
    char summary[80];
    if(counts[focus]==1) strcpy(summary,"1 option available");
    else if(counts[focus]) snprintf(summary,sizeof summary,"%zu %s available",counts[focus],units[focus]);
    else strcpy(summary,"Currently unavailable");
    box(6,7,308,89,15,0xc9c5ad,0xb7b391);
    box(7,6,306,88,14,WHITE,0xf4f4f1);
    box(7,6,306,20,10,0xfca842,0xec841e);
    box(7,17,306,9,0,0xf79932,0xec841e);
    text(160,16,285,0,0x462500,"Chalos   /   Pickup menu");
    text(160,46,292,3,INK,app_label(a,focus));
    box(19,66,282,1,0,0xd1cfbd,0xd1cfbd);
    text(160,80,282,1,MUTED,summary);
    for(int step=-2;step<=2;step++) {
        size_t index=(a->cursor+4+step)%4;
        int cx=160+step*81+u->slide;
        int distance=cx>160?cx-160:160-cx;
        int zoom=distance>=81?0:(81-distance)*24/81;
        int size=46+zoom, side=size+10;
        if(zoom>12) box(cx-side/2-6,147-side/2-6,side+12,side+13,11,0xffb446,0xeb770b);
        int mid=button(u,step?FOCUS:ROW,index,cx-side/2,147-side/2,side,side,false);
        photo((int)index,cx-size/2,mid-size/2,size);
    }
    nav(u,PICKUP,5,100,"B","Locations");
    nav(u,ROW,111,98,"A","Select");
    u->buttons[u->count-1].row=a->cursor;
    nav(u,CART_BUTTON,215,100,"X","Cart");
}
void ui_render(Ui *u,const App *a,uint16_t *top,uint16_t *bottom)
{
    size_t focus=a->cursor;
    if(u->pressed && !u->cancelled) {
        Button b=u->buttons[u->pressed-1];
        if(b.control==ROW || b.control==FOCUS) focus=b.row;
    }
    u->count=0;
    background(top,400);
    preview(a,focus);
    background(bottom,320);
    if(a->screen==MENU) { shelf(u,a,focus); return; }
    header(title(a));
    footer();
    if(a->screen==QR) {
        text(160,79,300,2,INK,a->cart.location->name);
        text(160,125,310,2,BROWN,"Scan with your phone to pay");
        text(160,152,310,1,INK,"Check the pickup location and total.");
        text(160,174,310,0,MUTED,"Payment status is shown on Square.");
        nav(u,RETURN,54,212,"B","Return to cart");
        return;
    }
    size_t n=app_rows(a),first=a->cursor/4*4;
    bool pages=n>4;
    int x=pages?38:10, w=320-2*x;
    bool large=n<=2;
    bool mods=a->screen==BURRITO_MOD || a->screen==SANDWICH_MOD;
    for(size_t i=first;i<n && i<first+4;i++) {
        int h=large?59:33;
        int y=large?50+(int)i*71:40+(int)(i-first)*39;
        int mid=button(u,ROW,i,x,y,w,h,focus==i);
        const char *label=app_label(a,i);

        int offset=0;
        if(a->screen==LOCATION) {
            char num[12];
            snprintf(num,sizeof num,"%02u",(unsigned)i+1);
            text(x+24,mid,40,1,BROWN,num);
            offset=12;
        } else if(mods && i+1<n) {
            box(x+10,mid-9,18,18,4,0x9fa7a0,WHITE);
            box(x+12,mid-7,14,14,3,WHITE,0xeeeeea);
            if(app_checked(a,i)) box(x+13,mid-6,12,12,3,0x38d9cf,TEAL);
            offset=12;
        } else if(a->screen==CART && i<a->cart.count) {
            photo(a->cart.items[i].kind,x+8,mid-(large?22:14),large?44:28);
            offset=16;
        } else if(a->screen==FLAVOR && a->draft.counts[i]) {
            char amount[16];
            snprintf(amount,sizeof amount,"x%u",a->draft.counts[i]);
            text(x+23,mid,40,0,BLUE,amount);
            offset=16;
        }
        text(160+offset,mid,w-50-2*offset,large && a->screen!=LOCATION?2:1,focus==i?BLUE:INK,label);
        if(!mods || i+1==n) arrow(x+w-18,mid,1);
    }
    if(pages) {
        int mid=button(u,PREV_PAGE,0,3,73,29,84,false);
        arrow(19,mid,-1);
        mid=button(u,NEXT_PAGE,0,288,73,29,84,false);
        arrow(298,mid,1);
    }
    if(a->screen==LOCATION) nav(u,EXIT_APP,7,110,"START","Exit");
    else nav(u,RETURN,7,106,"B",a->screen==FLAVOR && a->picked?"Undo":"Back");
    if(pages) {
        char page[32];
        snprintf(page,sizeof page,"%u / %u",(unsigned)(first/4+1),(unsigned)((n+3)/4));
        text(160,219,75,1,INK,page);
    }
    if(a->screen==CART && a->cursor<a->cart.count)
        nav(u,DELETE_ITEM,204,109,"Y","Remove");
    else if(mods && a->cursor+1<n) {
        int cy=button(u,ROW,n-1,202,204,112,31,false);
        text(258,cy,106,1,BLUE,"Add to cart");
    } else prompt(255,219,124,"A","Select");
}

void ui_status(Ui *u,Request req,const char *error,uint16_t *top,uint16_t *bottom)
{
    u->count=0;
    background(top,400);
    text(146,117,126,3,INK,"Chalos");
    text(256,117,140,3,ORANGE,"Everywhere");
    text(200,164,380,1,MUTED,error?"Connection problem":"Connecting to Chalos...");
    background(bottom,320);
    header(req==CHECKOUT_REQUEST?"Square checkout":req==MENU_REQUEST?"Menu":"Pickup locations");
    footer();
    if(!error) {
        text(160,108,302,2,INK,req==CHECKOUT_REQUEST?"Creating payment link...":"Loading...");
        text(160,142,300,1,MUTED,"Please wait");
    } else {
        text(160,82,308,2,BROWN,error);
        if(req==CHECKOUT_REQUEST) {
            text(160,119,306,1,INK,"A link may already exist.");
            text(160,146,306,1,INK,"Your cart is still here.");
            nav(u,RETURN,60,200,"B","Return to cart");
        } else {
            text(160,120,304,1,INK,"Check internet access and the clock.");
            nav(u,req==MENU_REQUEST?RETURN:EXIT_APP,7,142,req==MENU_REQUEST?"B":"START",req==MENU_REQUEST?"Locations":"Exit");
            nav(u,RETRY,171,142,"A","Retry");
        }
    }
}

/* A stylus press owns exactly one target. Leaving it cancels the tap. */
bool ui_touch(Ui *u,int x,int y,bool down,bool held,Button *release)
{
    int hit=0;
    *release=(Button){0};
    for(int i=0;i<u->count;i++) {
        Button b=u->buttons[i];
        if(x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h) hit=i+1;
    }
    if(down) {
        u->pressed=hit;
        u->cancelled=false;
        return hit!=0;
    }
    if(!u->pressed) return false;
    if(!held) {
        if(!u->cancelled) *release=u->buttons[u->pressed-1];
        u->pressed=0;
        return true;
    }
    if(hit!=u->pressed && !u->cancelled) {
        u->cancelled=true;
        return true;
    }
    return false;
}

bool ui_action(App *a,Button b,Action *action)
{
    size_t n=app_rows(a);
    switch(b.control) {
    case FOCUS:
        if(a->screen==MENU && b.row<4) { a->cursor=b.row; a->notice=NULL; }
        return false;
    case ROW:
        if(b.row>=n) return false;
        a->cursor=b.row;
        if(a->screen==CART && b.row<a->cart.count) return false;
        *action=ACCEPT;
        return true;
    case PREV_PAGE: case NEXT_PAGE: {
        size_t pages=(n+3)/4;
        if(!pages) return false;
        a->cursor=((a->cursor/4+(b.control==NEXT_PAGE?1:pages-1))%pages)*4;
        return false;
    }
    case RETURN: *action=BACK; return true;
    case DELETE_ITEM: *action=REMOVE; return true;
    case CART_BUTTON: *action=VIEW_CART; return true;
    case PICKUP: *action=CHANGE; return true;
    default: return false;
    }
}
