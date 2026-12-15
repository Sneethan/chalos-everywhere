/* Decode only the four button masks from the system's mapped CFNT.
 * The 3DS texture format stores each 8x8 block in Morton order. */
#include "ui.h"
#ifdef __3DS__
#include <3ds.h>
static unsigned spread(unsigned x)
{
    return (x&1) | ((x&2)<<1) | ((x&4)<<2);
}
bool system_button(unsigned key, unsigned char mask[16*16])
{
    if (R_FAILED(fontEnsureMapped())) return false;
    CFNT_s *font=fontGetSystemFont();
    if (!font) return false;
    int index=fontGlyphIndexFromCodePoint(font,0xe000+key);
    if(index<0 || index==fontGetInfo(font)->alterCharIndex) return false;
    TGLP_s *t=fontGetGlyphInfo(font);
    if(t->sheetFmt!=GPU_A4 && t->sheetFmt!=GPU_A8) return false;
    unsigned per=t->nRows*t->nLines;
    if(!per || (unsigned)index/per>=t->nSheets) return false;
    const unsigned char *sheet=fontGetGlyphSheetTex(font,index/per);
    unsigned x0=(index%t->nRows)*(t->cellWidth+1)+1;
    unsigned y0=(index%per/t->nRows)*(t->cellHeight+1)+1;
    unsigned sum=0;
    for(unsigned y=0;y<16;y++) for(unsigned x=0;x<16;x++) {
        unsigned px=x0+(2*x+1)*t->cellWidth/32, py=y0+(2*y+1)*t->cellHeight/32;
        unsigned off=(py&~7u)*t->sheetWidth+(px&~7u)*8+spread(px)+2*spread(py);
        if(off >= t->sheetSize*(t->sheetFmt==GPU_A4?2u:1u)) return false;
        unsigned alpha=t->sheetFmt==GPU_A4?((sheet[off/2]>>(4*(off%2)))&15)*17:sheet[off];
        mask[y*16+x]=alpha;
        sum+=alpha;
    }
    return sum>2500;
}
#else
bool system_button(unsigned key,unsigned char mask[16*16])
{
    (void)key;
    (void)mask;
    return false;
}
#endif
