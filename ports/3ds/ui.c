#include "ui.h"
#include "qr.h"
#include <stdio.h>
#include <string.h>

typedef unsigned Color;
enum { WHITE=0xffffff, INK=0x45433f, MUTED=0x625b4e, ORANGE=0xf28b1b,
       TEAL=0xe78316, BROWN=0x87470b, BLUE=0x554a35 };
typedef struct { unsigned char advance, pixels[32*32]; } Glyph;
typedef struct { unsigned char banner[400*170*3], thumb[80*80*3]; } Icon;
typedef enum {
    PHOTO_NONE = -1,
#define PHOTO(slot, name, id, crop) PHOTO_##name = slot,
#include "photos.def"
#undef PHOTO
    PHOTO_COUNT
} Photo;
/* Luminance and coverage, in the order emitted by pack_art.py. */
static struct {
    Glyph glyphs[4][95];
    Icon icons[PHOTO_COUNT];
    unsigned char face[4][20*20*2], start[52*20*2];
    unsigned char logo[104][320][4];
} art;
static uint16_t *frame;
static int width;

bool ui_load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    bool ok = fread(&art, 1, sizeof art, f) == sizeof art && fgetc(f) == EOF;
    fclose(f);
    return ok;
}

static Color mix(Color a, Color b, unsigned t)
{
    unsigned s = 256-t;
    return ((((a&0xff00ff)*s+(b&0xff00ff)*t)>>8)&0xff00ff) |
           ((((a&0xff00)*s+(b&0xff00)*t)>>8)&0xff00);
}
static uint16_t rgb565(Color c)
{
    return ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31);
}
static void dot(int x,int y,Color c,int alpha)
{
    if ((unsigned)x >= (unsigned)width || (unsigned)y >= 240 || !alpha) return;
    uint16_t *p = frame + x*240+239-y;
    if (alpha < 255)
        c = mix(((*p&0xf800)<<8)|((*p&0x7e0)<<5)|((*p&31)<<3), c, alpha);
    *p = rgb565(c);
}

/* Rounded gradients with a one-pixel antialiased edge. */
static void box(int x,int y,int w,int h,int r,Color c,Color d)
{
    /* Identical opaque columns are contiguous on the rotated LCD. */
    if(y>=0 && y+h<=240 && w>2*r) {
        int first=x+r<0?0:x+r, end=x+w-r>width?width:x+w-r;
        uint16_t column[240];
        for(int j=0;j<h;j++) column[h-1-j]=rgb565(mix(c,d,j*256/h));
        for(int i=first;i<end;i++)
            memcpy(frame+i*240+240-y-h,column,h*sizeof(*column));
        if(!r) return;
        for(int j=0;j<h;j++) {
            int dy=j<r?r-j:j>=h-r?j-h+r+1:0;
            Color shade=mix(c,d,j*256/h);
            for(int i=0;i<r;i++) {
                int dist=(r-i)*(r-i)+dy*dy-r*r;
                if(dist>=2*r) continue;
                int alpha=dist<=0?255:255-dist*255/(2*r);
                dot(x+i,y+j,shade,alpha);
                dot(x+w-1-i,y+j,shade,alpha);
            }
        }
        return;
    }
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
static Photo coffee_photo(const char *name)
{
    if (!strcmp(name,"Drip 12oz") || !strcmp(name,"Drip 16oz")) return PHOTO_DRIP;
    if (!strcmp(name,"Cold Brew - 12oz") || !strcmp(name,"Cold Brew - 16oz")) return PHOTO_COLD_BREW;
    return PHOTO_NONE;
}

/* The service provides labels, not Square photo IDs. Match known options
   exactly. Category art must represent something on the selected menu. */
static Photo match_photo(ch_kind kind,const char *option)
{
    switch (kind) {
    case CH_COFFEE: return coffee_photo(option);
    case CH_BURRITO:
        if (!strcmp(option,"regular") || !strcmp(option,"bacon") || !strcmp(option,"sausage"))
            return PHOTO_BURRITO;
        break;
    case CH_SANDWICH:
        if (!strcmp(option,"classic") || !strcmp(option,"spicy slaw")) return PHOTO_SANDWICH;
        break;
    case CH_EMPANADAS: return PHOTO_EMPANADAS;
    }
    return PHOTO_NONE;
}

static Photo category_photo(const ch_menu *m,ch_kind kind)
{
    if (kind==CH_EMPANADAS) return PHOTO_EMPANADAS;
    const ch_options *list=kind==CH_BURRITO?&m->types:kind==CH_SANDWICH?&m->sandwiches:&m->coffees;
    Photo selected=PHOTO_NONE;
    for (size_t i=0;i<list->count;i++) {
        Photo id=match_photo(kind,list->values[i]);
        if (id==PHOTO_DRIP) return id;
        if (id!=PHOTO_NONE) selected=id;
    }
    return selected;
}

static Photo item_photo(const ch_menu *m,const ch_item *d)
{
    if (d->kind==CH_EMPANADAS) {
        unsigned total=0;
        for (size_t i=0;i<m->flavors.count;i++) total+=d->counts[i];
        return total==13?PHOTO_PLATTER:PHOTO_EMPANADAS;
    }
    const ch_options *list=d->kind==CH_BURRITO?&m->types:d->kind==CH_SANDWICH?&m->sandwiches:&m->coffees;
    return d->choice<list->count?match_photo(d->kind,list->values[d->choice]):PHOTO_NONE;
}

static void text(int center,int y,int max,int f,Color color,const char *s);
static void photo(Photo id,int left,int top,int size)
{
    int w=size?size:400, h=size?size:170;
    int r=width==400?0:size/7;
    if (id==PHOTO_NONE) {
        box(left,top,w,h,r,0xf9f6e9,0xeae5cd);
        text(left+w/2,top+h/2,w-4,size?0:2,MUTED,size?"-":"Photo unavailable");
        return;
    }
    const unsigned char *src=size?art.icons[id].thumb:art.icons[id].banner;
    if(!size) {
        for(int y=0;y<h;y++) for(int x=0;x<w;x++,src+=3)
            frame[x*240+239-top-y]=rgb565((src[0]<<16)|(src[1]<<8)|src[2]);
        return;
    }
    /* Compute the source mapping once per axis, including clipped tiles. */
    int coord[240];
    for(int i=0;i<size;i++) coord[i]=i*80/size;
    int start=left<0?-left:0, end=left+w>width?width-left:w;
    for(int y=0;y<h;y++) for(int x=start;x<end;x++) {
        int dx=x<r?r-x:x>=w-r?x-w+r+1:0;
        int dy=y<r?r-y:y>=h-r?y-h+r+1:0;
        int dist=dx*dx+dy*dy-r*r;
        if(r && dist>=2*r) continue;
        int alpha=dist<=0?255:255-dist*255/(2*r);
        int offset=coord[y]*80+coord[x];
        const unsigned char *p=src+offset*3;
        dot(left+x,top+y,(p[0]<<16)|(p[1]<<8)|p[2],alpha);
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
    text(width/2,15,width==400?298:304,2,INK,label);
}

static void battery(const Ui *u)
{
    if(!u->battery_known) return;
    box(390,8,4,6,1,0x86847c,0x504d45);
    box(364,4,27,14,3,0x858681,0x44453f);
    box(365,5,25,12,2,WHITE,0xd9d9d4);
    box(367,7,21,8,1,0xbabcb5,0xeaeae7);
    unsigned n=u->battery_level;
    Color hi=n<=1?0xf97358:0xffc454,lo=n<=1?0xc43820:0xe78016;
    if(n) box(367,7,(int)n*4+1,8,1,hi,lo);
    if(u->charging) {
        for(int y=0;y<11;y++) {
            int x=377+(y<5?1-y/2:2-(y-5)/2);
            box(x-1,5+y,y==5?6:3,1,0,0x423925,0x423925);
        }
    }
}

static void bar(const char *place)
{
    box(0,0,400,21,0,0xfdfdfa,0xe6e6e3);
    box(0,20,400,2,0,0xb7b5aa,0xfaf9ee);
    box(5,2,64,17,8,0x4d92b8,0x24618e);
    box(6,3,62,15,7,0x407fa9,0x236492);
    box(13,3,48,1,0,0x89bedd,0x89bedd);
    text(37,10,56,0,WHITE,"Pickup");
    text(200,10,250,1,INK,place);
}
static void prompt(int cx,int cy,int max,const char *key,const char *label)
{
    const char *letters="ABXY";
    const char *k=strchr(letters,key[0]);
    const unsigned char *pixels=k ? art.face[k-letters] : art.start;
    int kw=k ? 20 : 52;
    int gap=5;
    int available=max-kw-gap;
    int f=measure(1,label)>available ? 0 : 1;
    int w=measure(f,label);
    if(w>available) w=available;
    int x=cx-(kw+gap+w)/2;
    for(int y=0;y<20;y++) for(int i=0;i<kw;i++,pixels+=2)
        dot(x+i,cy-10+y,pixels[0]*0x010101u,pixels[1]);
    text(x+kw+gap+w/2,cy,available,f,INK,label);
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
    box(14,64,121,121,0,WHITE,0xdcd8bc);
    photo(item_photo(m,d),19,69,111);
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
        /* The bevel sits entirely outside the white four-module quiet zone. */
        box(89,11,222,222,17,0xead08a,0xc9ac65);
        box(89,9,222,222,17,0xf7a134,0xc26508);
        box(90,10,220,219,16,0xffdf90,0xf78c13);
        box(92,12,216,215,14,0xffb435,0xec7710);
        box(96,16,208,208,10,0xd8750b,0xffda82);
        box(98,18,204,204,8,WHITE,WHITE);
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
    if(a->screen==RESET || a->screen==CONFIRM || a->screen==CART) {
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
    Photo id=PHOTO_PLATTER;
    if(a->screen==MENU) id=category_photo(&a->menu,a->shelf[i]);
    else if(a->screen==TYPE || a->screen==VERSION || a->screen==SIZE)
        id=match_photo(a->draft.kind,label);
    else if(a->screen==SALSA) id=item_photo(&a->menu,&a->draft);
    else if(a->screen==PACK) id=!strcmp(label,"13 empanadas")?PHOTO_PLATTER:PHOTO_EMPANADAS;
    else if(a->screen==FLAVOR) id=a->pack==13?PHOTO_PLATTER:PHOTO_EMPANADAS;
    bar(place);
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
    bool primary=!key[0] || key[0]=='A';
    int index=u->count++;
    u->buttons[index]=(Button){x,202,w,36,c,0};
    bool down=u->pressed==index+1 && !u->cancelled;
    int y=down?205:202, mid=y+16;
    box(x,205,w,33,8,0xaba99d,0x8a897f);
    box(x,y,w,33,8,primary?0xf2a337:0xb1b4ae,primary?0xd57a10:0x858e90);
    box(x+1,y+1,w-2,31,7,WHITE,primary?0xffc85c:0xd0d6d7);
    box(x+2,y+2,w-4,29,6,down?0xf3ab38:WHITE,down?0xffe39c:primary?0xffdf8a:0xe1e6e7);
    if (*key) prompt(x+w/2,mid,w-6,key,label);
    else text(x+w/2,mid,w-6,1,INK,label);
}
static void footer(void)
{
    box(0,198,320,42,0,0xfff9dd,0xebe2be);
    box(0,198,320,1,0,0xd5c99d,0xd5c99d);
}
static void arrow(int x,int y,int sign)
{
    for(int i=0;i<6;++i) {
        box(x+sign*i,y+i-5,3,2,0,TEAL,TEAL);
        box(x+sign*i,y+5-i,3,2,0,TEAL,TEAL);
    }
}

/* Travel first, then let the focus frame grow and settle. Zero is
 * the resting state so a zero-initialized Ui is ready to draw. */
bool ui_motion(Ui *u,int from,uint64_t ms)
{
    u->slide=0;
    u->ring=0;
    if(ms<210) {
        int t=(int)ms;
        int remain=210-t;
        u->slide=(int)((int64_t)from*remain*remain*(210+2*t)/(210*210*210));
        u->ring=-1;
    } else if(ms<330) {
        int t=(int)ms-210;
        u->ring=t<75 ? 1+t*7/75 : 8-(t-75)*2/45;
    }
    return ms<330;
}

/* Repaint just the animated band using the same gradient as background(). */
static void clear_band(uint16_t *bottom,int x,int w,int y,int end)
{
    frame=bottom;
    width=320;
    uint16_t column[240];
    for(int j=y;j<end;j++) column[end-j-1]=rgb565(mix(0xfffce6,0xf1eab3,j*256/240));
    for(int i=x;i<x+w;i++) memcpy(bottom+i*240+240-end,column,(end-y)*sizeof(*column));
}

static void shelf_footer(Ui *u,const App *a)
{
    footer();
    nav(u,PICKUP,5,112,"B","Locations");
    nav(u,ROW,121,92,"A","Select");
    u->buttons[u->count-1].row=a->cursor;
    nav(u,CART_BUTTON,219,96,"X","Cart");
}

static void draw_tiles(Ui *u,const App *a,uint16_t *bottom)
{
    clear_band(bottom,0,320,98,198);
    u->count=0;
    const ch_menu *m=a->cart.menu;
    /* Draw neighbours around the visible centre as the target moves. */
    int count=(int)a->shelf_count;
    int reach=count>1 ? 3 : 0;
    int center=-u->slide/81;
    for(int step=center-reach;step<=center+reach;step++) {
        int index=((int)a->cursor+step)%count;
        if(index<0) index+=count;
        int cx=160+step*81+u->slide;
        if (cx < -40 || cx >= 360) continue;
        int distance=cx>160?cx-160:160-cx;
        int zoom=distance>=81?0:(81-distance)*24/81;
        int size=46+zoom, side=size+10;
        if(!step && !u->slide && u->ring>=0) {
            int r=u->ring ? u->ring : 6;
            int x=cx-side/2-r, y=147-side/2-r, w=side+2*r;
            box(x,y+1,w,w,9+r,0xffaf17,0xe97608);
            box(x,y,w,w,9+r,0xffce38,0xf68a06);
            if(r>=4) box(x+10+r,y+1,w-20-2*r,2,1,0xffed93,0xffd053);
        }
        int mid=button(u,step?FOCUS:ROW,index,cx-side/2,147-side/2,side,side,false);
        photo(category_photo(m,a->shelf[index]),cx-size/2,mid-size/2,size);
    }
}

/* Animation frames reuse the stationary footer from the full menu draw. */
void ui_tiles(Ui *u,const App *a,uint16_t *bottom)
{
    if(u->count<3) { draw_tiles(u,a,bottom); shelf_footer(u,a); return; }
    Button controls[3];
    memcpy(controls,u->buttons+u->count-3,sizeof controls);
    draw_tiles(u,a,bottom);
    controls[1].row=a->cursor;
    memcpy(u->buttons+u->count,controls,sizeof controls);
    u->count+=3;
}

/* The selected box stays centered. Neighbours move focus, the centre opens. */
static void shelf(Ui *u,const App *a,size_t focus)
{
    const ch_menu *m=a->cart.menu;
    size_t counts[]={m->flavors.count,m->types.count,m->sandwiches.count,m->coffees.count};
    const char *units[]={"flavors","types","versions","sizes"};
    char summary[80];
    ch_kind kind=a->shelf[focus];
    if(counts[kind]==1) strcpy(summary,"1 option available");
    else if(counts[kind]) snprintf(summary,sizeof summary,"%zu %s available",counts[kind],units[kind]);
    else strcpy(summary,"Currently unavailable");
    box(6,7,308,89,15,0xc9c5ad,0xb7b391);
    box(7,6,306,88,14,WHITE,0xf4f4f1);
    box(7,6,306,20,10,0xfca842,0xec841e);
    box(7,17,306,9,0,0xf79932,0xec841e);
    text(160,16,285,0,0x462500,"Chalos   /   Pickup menu");
    text(160,46,292,3,INK,app_label(a,focus));
    box(19,66,282,1,0,0xd1cfbd,0xd1cfbd);
    text(160,80,282,1,MUTED,summary);
    draw_tiles(u,a,frame);
    shelf_footer(u,a);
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
    battery(u);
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
            photo(item_photo(a->cart.menu,&a->cart.items[i]),x+8,mid-(large?22:14),large?44:28);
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
        text(17,mid-15,22,0,MUTED,"L");
        arrow(19,mid+9,-1);
        mid=button(u,NEXT_PAGE,0,288,73,29,84,false);
        text(302,mid-15,22,0,MUTED,"R");
        arrow(298,mid+9,1);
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
        nav(u,ROW,204,109,"","Add to cart");
        u->buttons[u->count-1].row=n-1;
    } else if(n) {
        nav(u,ROW,204,109,"A","Select");
        u->buttons[u->count-1].row=a->cursor;
    }
}

/* A paper takeaway bag hops twice, then rests. No network state or
 * menu data is read while the request thread owns those objects. */
void ui_loading(uint16_t *bottom,uint64_t elapsed)
{
    clear_band(bottom,116,88,39,133);
    int t=elapsed%1440;
    int hop=t<480 ? t : t<840 ? t-480 : 0;
    int span=t<480 ? 480 : 360;
    int lift=4*hop*(span-hop)*(t<480?15:7)/(span*span);
    int squash=t>=480 && t<540 ? 3 : t>=840 && t<920 ? 2 : 0;
    int y=76-lift+squash, h=44-squash;
    int w=48+squash*2, x=160-w/2;
    box(131+lift/2,121,58-lift,6,3,0xe2d39a,0xeee1ad);
    box(146,y-16,28,26,12,0xc36910,0xf09b21);
    box(149,y-13,22,21,9,0xfffcdf,0xf9f5d3);
    box(x,y,w,h,5,0xe78a13,0xb85c0e);
    box(x+1,y+1,w-2,h-3,4,0xffc13d,0xf28813);
    box(x+2,y+2,w-4,4,2,0xffe48a,0xffd455);
    for(int k=0;k<5;k++)
        box(x+4+k*8,y+8,4,4,2,0xffdb75,0xffc758);
    text(160,y+h/2+4,36,3,0xd97809,"C");
    text(160,y+h/2+3,36,3,WHITE,"C");
    clear_band(bottom,128,64,172,192);
    for(int i=0;i<3;i++) {
        int phase=(t+1440-i*160)%1440;
        int bounce=phase<400 ? phase*(400-phase)/8000 : 0;
        Color c=bounce ? ORANGE : 0xd4b976;
        box(140+i*16,180-bounce,8,8,4,c,c);
    }
}

void ui_status(Ui *u,Request req,const char *error,uint16_t *top,uint16_t *bottom)
{
    u->count=0;
    background(top,400);
    battery(u);
    for(int y=0;y<104;y++) for(int x=0;x<320;x++) {
        const unsigned char *p=art.logo[y][x];
        dot(x+40,y+48,(p[0]<<16)|(p[1]<<8)|p[2],p[3]);
    }
    text(200,180,380,1,MUTED,error?"Connection problem":"Connecting to Chalos...");
    background(bottom,320);
    header(req==CHECKOUT_REQUEST?"Square checkout":req==MENU_REQUEST?"Menu":"Pickup locations");
    footer();
    if(!error) {
        text(160,151,302,2,INK,req==CHECKOUT_REQUEST?"Creating payment link":
             req==MENU_REQUEST?"Loading menu":"Finding pickup locations");
        ui_loading(bottom,0);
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

/* Positive Y points up on the 3DS. Use hysteresis so small movements
 * around the engagement threshold cannot generate repeated presses. */
int ui_circle(CirclePad *pad,bool shelf,int x,int y,uint64_t now)
{
    int axis=shelf ? x : -y;
    int dir=axis<0 ? -1 : 1;
    int magnitude=axis*dir;
    if(magnitude<40) pad->direction=0;
    if(dir!=pad->direction) {
        if(magnitude<65) return 0;
        pad->direction=dir;
        pad->repeat_at=now+360;
    } else {
        if(now<pad->repeat_at) return 0;
        pad->repeat_at=now+(shelf ? 220 : 145);
    }
    return dir;
}

bool ui_action(App *a,Button b,Action *action)
{
    size_t n=app_rows(a);
    switch(b.control) {
    case FOCUS:
        if(a->screen==MENU && b.row<a->shelf_count) { a->cursor=b.row; a->notice=NULL; }
        return false;
    case ROW:
        if(b.row>=n) return false;
        a->cursor=b.row;
        if(a->screen==CART && b.row<a->cart.count) return false;
        *action=ACCEPT;
        return true;
    case PREV_PAGE: case NEXT_PAGE: {
        size_t pages=(n+3)/4;
        if(pages<2) return false;
        a->notice=NULL;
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
