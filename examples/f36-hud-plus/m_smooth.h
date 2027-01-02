/* Host-generated coverage for the 192 x 96 HUD. All coordinates in the
 * cursor test are in sixteenths of one pixel. No floating point on ARM. */
#pragma once
struct m_cell {
    unsigned short pos;
    u8 tick, base_amber, base_red, ink, amber, red, mask[8];
};
struct m_plane { int tx, ty, bias; };
#include "out/m_geometry.h"

static unsigned m_channel(u32 ink,u32 tick,u32 head,unsigned shift,
                          int n,int t,int a,int r,int c) {
    return (((ink>>shift)&255)*n+((tick>>shift)&255)*t+((AMBER>>shift)&255)*a+
            ((RED>>shift)&255)*r+((head>>shift)&255)*c+32)>>6;
}
static u32 m_blend(u32 ink,u32 tick,u32 head,int n,int t,int a,int r,int c) {
    if (n==64) return ink;
    if (t==64) return tick;
    return BLACK | m_channel(ink,tick,head,16,n,t,a,r,c)<<16 |
                   m_channel(ink,tick,head,8,n,t,a,r,c)<<8 |
                   m_channel(ink,tick,head,0,n,t,a,r,c);
}
static int band_tip(int rpm) {
    if(rpm<=0) return 0;
    if(rpm>=8000) return 800;
    int step=(rpm+5)/10;
    /* Do not round into the white cursor zone before its actual boundary. */
    return step==740 && rpm<7400 ? 739 : step;
}
static void band(u32 *p,int rpm,const struct hud_theme *theme,int night) {
    int tip=band_tip(rpm);
    const struct m_plane *plane=&m_planes[tip];
    const int limit=8*(plane->tx-plane->ty);
    const u32 head=night || theme->ink==themes[1][BASE].ink || tip>=740 ? WHITE : RED;
    for(int i=0;i<COUNT_OF(m_cells);i++) {
        const struct m_cell *z=&m_cells[i];
        const int x=z->pos%M1_W, y=z->pos/M1_W;
        const int d=(16*x+8)*plane->tx+(16*y+8)*plane->ty+plane->bias;
        int n=0,a=z->base_amber,r=z->base_red,c=0;
        if(tip && d < -M_TIP-limit) {
            n=z->ink; a=z->amber; r=z->red;
        } else if(tip && d<=limit) {
            /* Re-sample only pixels at the moving tip. Covered samples
             * replace any high-range stripe beneath the cursor. */
            for(int j=0;j<8;j++) if(z->mask[j]) {
                int w=d+(2*j-7)*plane->ty-7*plane->tx;
                for(int k=0;k<8;k++,w+=2*plane->tx) {
                    if(w>0 || !(z->mask[j]&(1u<<k))) continue;
                    const int sx=16*x+2*k+1;
                    const int red=sx>=M_HOT_X, amber=sx>=M_WARN_X && !red;
                    /* On the horizontal run the zone stripe ends at y=22.25. */
                    if(16*y+2*j+1<356 && sx<=176*16) {a-=amber; r-=red;}
                    if(w>=-M_TIP) ++c;
                    else if(red) ++r;
                    else if(amber) ++a;
                    else ++n;
                }
            }
        }
        p[z->pos]=m_blend(theme->ink,theme->tick,head,n,z->tick,a,r,c);
    }
    static const u8 label_x[]={13,49,85,127,170};
    for(int k=0;k<5;k++)
        letter(p,GLYPH(mh_lab,'0'+2*k),label_x[k],k?31:62,12,10,theme->tick);
}
static void lamps(u32 *p,int stage) {
    for(int k=0;k<stage && k<3;k++) for(int y=0;y<7;y++) for(int x=0;x<16;x++) {
        int hits=m_lamp[y][x];
        if(!hits) continue;
        int col=43+k*15+x;
        u32 lit=m_blend(AMBER,0,0,hits,0,0,0,0);
        put(p,col,y+4,lit); put(p,200-col,y+4,lit);
    }
    if(stage==4) for(int y=4;y<11;y++) for(int x=90;x<=110;x++) put(p,x,y,RED);
}
/* Average the original 8-bit glyph coverage. Cache only the current
 * scale, so a gear change needs no heap and never retains an old glyph. */
static void m_gear(u32 *p,const struct mhglyph *g,int w,u32 ink) {
    if(!g) return;
    u8 cols[24*8];
    for(int x=0;x<8*w;x++) cols[x]=(u8)sl_udiv((2*x+1)*g->w,16*w);
    for(int y=0;y<32;y++) {
        unsigned sums[24]={0};
        for(int j=0;j<8;j++) {
            const u8 *line=g->a+(((16*y+2*j+1)*g->h)>>9)*g->w;
            for(int x=0;x<8*w;x++) sums[x>>3]+=line[cols[x]];
        }
        for(int x=0;x<w;x++) if(sums[x]) {
            unsigned a=(sums[x]+32)>>6;
            put(p,49-w/2+x,46+y,BLACK|(((((ink>>16)&255)*a+127)/255)<<16)|
                (((((ink>>8)&255)*a+127)/255)<<8)|(((ink&255)*a+127)/255));
        }
    }
}
