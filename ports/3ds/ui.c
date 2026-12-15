#include "ui.h"
#include "qr.h"
#include <stdio.h>
#include <string.h>

typedef unsigned Color;
enum { WHITE=0xffffff, INK=0x454641, MUTED=0x716553, ORANGE=0xef7910,
       TEAL=0x00acb0, BROWN=0x894118, BLUE=0x156676 };
typedef struct { unsigned char advance, pixels[32*32]; } Glyph;
typedef struct { unsigned char big[112*112*4], small[48*48*4]; } Icon;
static struct { Glyph glyphs[4][95]; Icon icons[9]; } art;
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
static void icon(int id,int cx,int cy,int size)
{
    const Icon *img = &art.icons[id];
    int src = size<=48 ? 48 : 112;
    const unsigned char *data = size<=48 ? img->small : img->big;
    for (int y=0;y<size;y++) for (int x=0;x<size;x++) {
        const unsigned char *p=data+4*((y*src/size)*src+x*src/size);
        dot(cx-size/2+x,cy-size/2+y,(p[0]<<16)|(p[1]<<8)|p[2],p[3]);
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
    box(0,0,w,240,0,w==400?0xffedbd:0xf5f5ee,w==400?0xfff9e9:0xe1e5de);
    for (int y=0;y<240;y+=8)
        for (int x=y%16?4:0;x<w;x+=8) dot(x,y,0xb28b64,48);
}
static void header(const char *label)
{
    box(0,0,width,32,0,0xffb42b,0xf57d0c);
    box(0,1,width,1,0,0xffdd72,0xffdd72);
    box(0,31,width,2,0,0xcf6717,WHITE);
    text(width/2,16,width-16,2,0xbd5b10,label);
    text(width/2,15,width-16,2,WHITE,label);
}
static void canopy(void)
{
    for (int i=0;i<16;i++) {
        bool orange=i%2==0;
        box(i*25,-13,25,42,11,0xf4c180,0xe7ba7f);
        box(i*25,-15,25,41,11,orange?0xffb627:WHITE,orange?0xf57a0f:0xfff2cb);
        box(i*25,12,25,2,0,orange?0xd95d00:0xf1dbb3,orange?0xff9d1e:WHITE);
    }
}
static void badge(int id)
{
    box(137,37,126,126,63,0xfad28d,0xe6ac5c);
    box(138,36,124,124,62,WHITE,0xfff7d6);
    box(142,40,116,116,58,0xffe5aa,WHITE);
    box(144,42,112,112,56,0xfff7e0,WHITE);
    icon(id,200,98,112);
    for (int sign=-1;sign<=1;sign+=2) for(int i=0;i<3;i++) {
        int x=200+sign*(77+(i%2)*15);
        int y=70+i*27;
        for(int j=-5;j<=5;j++) {
            int r=j==0?5:(j==1||j==-1?2:0);
            box(x-r,y+j,r*2+1,1,0,0xffbb31,0xffbb31);
        }
    }
}
static int location_icon(const ch_location *loc)
{
    if (!strcmp(loc->id,"downtown")) return 5;
    return !strcmp(loc->id,"taraval")?6:7;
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
    icon(d->kind,76,119,112);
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
    canopy();
    char subtitle[150]="";
    const char *label=app_label(a,i);
    int id=4;
    if (a->screen==CART && i<a->cart.count) {
        details(a,&a->cart.items[i],label);
        return;
    }
    if (a->screen==BURRITO_MOD || a->screen==SANDWICH_MOD) {
        details(a,&a->draft,title(a));
        return;
    }
    if (a->screen==LOCATION) {
        id=location_icon(&a->config.locations[i]);
        const ch_day *days=a->config.locations[i].days;
        bool weekdays=days[0].count==1;
        for(int day=1;day<5;day++)
            if(days[day].count!=1 || days[day].windows[0].start!=days[0].windows[0].start ||
               days[day].windows[0].end!=days[0].windows[0].end) weekdays=false;
        if(weekdays) {
            ch_window w=days[0].windows[0];
            snprintf(subtitle,sizeof subtitle,"Mon - Fri   %02d:%02d - %02d:%02d",w.start/60,w.start%60,w.end/60,w.end%60);
        } else strcpy(subtitle,"San Francisco, CA");
        if(!days[5].count && !days[6].count)
            text(200,225,378,0,MUTED,"Closed on weekends");
        else if(days[5].count==1 && !days[6].count) {
            ch_window sat=days[5].windows[0];
            char weekend[80];
            snprintf(weekend,sizeof weekend,"Sat   %02d:%02d - %02d:%02d     Sun   Closed",
                     sat.start/60,sat.start%60,sat.end/60,sat.end%60);
            text(200,225,378,0,MUTED,weekend);
        }
    } else if (a->screen==MENU && i<4) {
        const ch_menu *m=a->cart.menu;
        const ch_options *options[]={&m->flavors,&m->types,&m->sandwiches,&m->coffees};
        const char *units[]={"flavor","burrito","sandwich","coffee"};
        size_t n=options[i]->count;
        id=(int)i;
        snprintf(subtitle,sizeof subtitle,"%zu %s%s available",n,units[i],
                 n==1?"":i==2?"es":"s");
    } else if (a->screen==CONFIRM || a->screen==RESET) {
        label=a->cart.location->name;
        strcpy(subtitle,a->screen==RESET?"Changing location clears your cart.":"Send this cart to Chalos for a payment link?");
    } else if (a->screen==CART || a->screen==MENU) {
        snprintf(subtitle,sizeof subtitle,"%zu cart line%s",a->cart.count,a->cart.count==1?"":"s");
    } else {
        id=(int)a->category;
        if (a->screen==FLAVOR)
            snprintf(subtitle,sizeof subtitle,"%zu of %zu picked   /   %u of this flavor",a->picked,a->pack,a->draft.counts[i]);
        else snprintf(subtitle,sizeof subtitle,"%s",a->cart.location->name);
    }
    badge(id);
    text(200,179,380,3,BROWN,label);
    text(200,205,380,1,INK,a->notice && i==a->cursor?a->notice:subtitle);
    if (a->screen==FLAVOR)
        text(200,226,380,0,MUTED,"Pick again for another of the same flavor");
    if (a->screen==MENU || a->screen==CONFIRM)
        text(200,226,380,0,MUTED,a->screen==MENU?a->cart.location->name:"Review the total on your phone before paying.");
}

static int button(Ui *u,Control control,size_t row,int x,int y,int w,int h,bool focus)
{
    int index=u->count++;
    u->buttons[index]=(Button){x,y,w,h,control,row};
    bool down=u->pressed==index+1 && !u->cancelled;
    if(focus) {
        box(x-3,y-3,w+6,h+7,11,0x2ededd,0x009aa3);
        box(x-1,y-1,w+2,h+3,9,WHITE,0xeaffff);
    }
    if(!down) box(x,y+2,w,h,8,0xb6bdb8,0xa7aca7);
    if(down) y+=2;
    box(x,y,w,h,8,down?TEAL:0xb8bbb7,focus?0x17b3b2:0x999f9b);
    box(x+1,y+1,w-2,h-2,7,down?0x86e1dc:WHITE,down?0xe1fff8:focus?0xc4faf5:0xe1e5df);
    if(!down) box(x+4,y+2,w-8,2,1,WHITE,WHITE);
    return y+h/2;
}
static void focus_corners(int x,int y,int w,int h)
{
    for(int i=0;i<4;i++) {
        int left=i%2==0, above=i<2;
        int px=left?x-4:x+w+1, py=above?y-4:y+h+1;
        box(px-1,py-(above?1:9),5,14,2,WHITE,WHITE);
        box(px-(left?1:9),py-1,14,5,2,WHITE,WHITE);
        box(px,py-(above?0:8),3,11,1,0x22e3e0,0x00a8b2);
        box(px-(left?0:8),py,11,3,1,0x22e3e0,0x00a8b2);
    }
}

static void nav(Ui *u,Control c,int x,int w,const char *label)
{
    int mid=button(u,c,0,x,204,w,31,false);
    text(x+w/2,mid,w-6,1,c==DELETE_ITEM?0xb34825:INK,label);
}
static void footer(void)
{
    box(0,198,320,42,0,0xc6c9c4,0xf7f8f5);
    box(0,199,320,2,0,WHITE,0xe6eae4);
}
static void arrow(int x,int y,int sign)
{
    for(int i=0;i<6;++i) {
        box(x+sign*i,y+i-5,3,2,0,TEAL,TEAL);
        box(x+sign*i,y+5-i,3,2,0,TEAL,TEAL);
    }
}

void ui_render(Ui *u,const App *a,uint16_t *top,uint16_t *bottom)
{
    size_t focus=a->cursor;
    if(u->pressed && !u->cancelled) {
        Button b=u->buttons[u->pressed-1];
        if(b.control==ROW) focus=b.row;
    }
    u->count=0;
    background(top,400);
    preview(a,focus);
    background(bottom,320);
    header(title(a));
    footer();
    if(a->screen==QR) {
        icon(8,160,76,68);
        text(160,125,310,2,BROWN,"Scan with your phone to pay");
        text(160,152,310,1,INK,"Check the pickup location and total.");
        text(160,174,310,0,MUTED,"Payment status is shown on Square.");
        nav(u,RETURN,54,212,"B   Return to cart");
        return;
    }
    if(a->screen==MENU) {
        for(int i=0;i<4;i++) {
            int x=9+(i%2)*156,y=41+(i/2)*79;
            int mid=button(u,ROW,i,x,y,146,70,focus==(size_t)i);
            static const Color tints[]={0xffe6b2,0xffd8cc,0xdff3bb,0xcfeaff};
            if (focus==(size_t)i) focus_corners(x,y,146,70);
            else if (mid==y+35) box(x+2,y+2,142,66,6,WHITE,tints[i]);
            icon(i,x+73,mid-10,48);
            text(x+73,mid+20,139,1,INK,app_label(a,i));
        }
        char cart[32];
        snprintf(cart,sizeof cart,"X    Cart (%zu)",a->cart.count);
        nav(u,PICKUP,6,145,"B    Locations");
        int cy=button(u,CART_BUTTON,0,163,204,151,31,a->cursor==4);
        icon(4,188,cy,26);
        text(249,cy,112,1,BLUE,cart);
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
        if(focus==i) focus_corners(x,y,w,h);
        int offset=0;
        if(a->screen==LOCATION) {
            icon(location_icon(&a->config.locations[i]),x+33,mid,large?48:30);
            offset=24;
        } else if(mods && i+1<n) {
            box(x+10,mid-9,18,18,4,0x9fa7a0,WHITE);
            box(x+12,mid-7,14,14,3,WHITE,0xeeeeea);
            if(app_checked(a,i)) box(x+13,mid-6,12,12,3,0x38d9cf,TEAL);
            offset=12;
        } else if(a->screen==CART && i<a->cart.count) {
            icon(a->cart.items[i].kind,x+24,mid,large?44:30);
            offset=16;
        } else if(a->screen==FLAVOR && a->draft.counts[i]) {
            char amount[16];
            snprintf(amount,sizeof amount,"x%u",a->draft.counts[i]);
            text(x+23,mid,40,0,BLUE,amount);
            offset=16;
        }
        text(160+offset,mid,w-40-2*offset,large?2:1,focus==i?BLUE:INK,label);
        if(!mods || i+1==n) arrow(x+w-18,mid,1);
    }
    if(pages) {
        int mid=button(u,PREV_PAGE,0,3,73,29,84,false);
        arrow(19,mid,-1);
        mid=button(u,NEXT_PAGE,0,288,73,29,84,false);
        arrow(298,mid,1);
    }
    if(a->screen==LOCATION) nav(u,EXIT_APP,7,110,"START  Exit");
    else nav(u,RETURN,7,106,a->screen==FLAVOR && a->picked?"B    Undo":"B    Back");
    if(pages) {
        char page[32];
        snprintf(page,sizeof page,"%u / %u",(unsigned)(first/4+1),(unsigned)((n+3)/4));
        text(160,219,75,1,INK,page);
    }
    if(a->screen==CART && a->cursor<a->cart.count)
        nav(u,DELETE_ITEM,204,109,"Y   Remove");
    else if(mods && a->cursor+1<n) {
        int cy=button(u,ROW,n-1,202,204,112,31,false);
        text(258,cy,106,1,BLUE,"Add to cart");
    } else text(255,219,124,1,BLUE,"A   Select");
}

void ui_status(Ui *u,Request req,const char *error,uint16_t *top,uint16_t *bottom)
{
    u->count=0;
    background(top,400);
    canopy();
    badge(req==CHECKOUT_REQUEST?4:7);
    text(200,181,380,3,BROWN,"Chalos Everywhere");
    text(200,211,380,1,INK,error?"Connection problem":"Connecting to Chalos...");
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
            nav(u,RETURN,60,200,"B   Return to cart");
        } else {
            text(160,120,304,1,INK,"Check internet access and the clock.");
            nav(u,req==MENU_REQUEST?RETURN:EXIT_APP,7,142,req==MENU_REQUEST?"B   Locations":"START   Exit");
            nav(u,RETRY,171,142,"A   Retry");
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
