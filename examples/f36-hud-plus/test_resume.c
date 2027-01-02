/* Exercise the HUD Plus worker across the real ordering of a 6WB factory
 * handoff. Releasing the claim removes this session from the FACTORY end
 * recipients. CAPs replies follow the events, often on the next poll. */
#define REV_HOST
#include "rev.c"
#include <stdio.h>
#include <string.h>
#include <assert.h>

enum trial { NORMAL, LATE, WRAP, NO_OWNER, NO_START, NO_FACTORY_CAP, NO_RELEASE,
    UNEXPECTED_GENERATION, RESTART, PREEMPT, ROUTE_START, BMW_NAV, REOPEN,
    OWNER, RESIZE, NIGHT, DISABLED, NO_DATA, STALE_DATA, CAP_CHANGE, BUSY,
    SHORT, TIMEOUT_HOLD, MISSING_ENABLE, FIRST_REV, SECOND_REV, LEVEL, OVERLAY,
    LAYOUT_CHANGE, MINI, DIGITAL, TEST_RUN, LOST_PROBE, LATE_GEOMETRY, PERMISSION,
    START_TIMEOUT, END_TIMEOUT, MID_NIGHT, AGAIN, FROZEN, BUS_OFF, PREVIOUS_APP,
    NEAR_TIMEOUT, QUEUED_END, QUEUED_OWNER, QUEUED_STALE,
    QUICK, QUICK_MINI, QUICK_DIGITAL, QUICK_QUEUED, QUICK_FROZEN,
    QUICK_AGAIN, QUICK_GEOMETRY, QUICK_OWNER, QUICK_DELAY, COUNT };
static enum trial scenario;
static unsigned tick, step, stop, base, owned, held, fast, bitmap_at, resumed_at;
static unsigned handle, elapsed, resumed_ms, source_offset;
static uint64_t now(void) {
    if (scenario>=QUICK && tick>=stop) return 10000u+100u*stop+elapsed;
    return 10000u+100u*tick;
}
static int running(void) { return tick<stop+61; }
static int returning(void) { return tick>=stop+1; }
static int layout(void) {
    if (scenario==MINI || scenario==QUICK_MINI) return LAYOUT_COMPACT;
    if (scenario==DIGITAL || scenario==QUICK_DIGITAL || (scenario==LAYOUT_CHANGE && returning())) return LAYOUT_DIGITAL;
    return LAYOUT_FULL;
}
static int fetch(const char *path, void *dst, unsigned len) {
    if (same(path,TEST) && scenario==TEST_RUN && tick==stop+2) {
        memcpy(dst,"99999",5); return 5;
    }
    if (same(path,MODE)) {
        if (scenario==DISABLED && tick==stop+2) { memcpy(dst,"off",3); return 3; }
        memcpy(dst,"arrows",6); return 6;
    }
    if (!same(path,REV_DATA)) return -1;
    assert(len==sizeof(struct RevData));
    unsigned t=(unsigned)now()-80;
    if (scenario>=QUICK && returning()) t=(unsigned)now()-((unsigned)now()-source_offset)%100;
    if (scenario==QUICK_FROZEN && returning() && tick<=stop+6) t=10000+100*stop+50;
    if (scenario==NO_DATA && tick==stop+2) return -1;
    if (scenario==STALE_DATA && returning() && tick<=stop+5) t=10000+100*stop;
    if (scenario==FROZEN && returning() && tick<=stop+4) t=10000+100*(stop+1);
    // Exercise one change before short/long alerts and one during an alert.
    int profile=((scenario==FIRST_REV || scenario==SECOND_REV) && tick<27) ||
                (scenario==QUEUED_END && tick<60) ? 3 : 4;
    struct RevData data={REV_MAGIC,t,returning()?2300:1800,returning()?6:5,profile,
                         scenario==BMW_NAV && tick==stop+2,t^REV_MAGIC};
    memcpy(dst,&data,len);
    return len;
}
static int signalIdle(uint64_t stamp,int on) { held=on; return 1; }
static int32_t setting(uint32_t key,int32_t fallback) {
    if (key==4) return layout()==LAYOUT_COMPACT;
    if (key==5) return layout()==LAYOUT_DIGITAL;
    assert(key==3 && fallback==0);
    return !(scenario==MISSING_ENABLE && tick==stop+2);
}
static int route(struct cpa_route *r) {
    memset(r,0,sizeof *r);
    r->valid=1;
    r->route_state=scenario==ROUTE_START && tick==stop+2;
    return 1;
}
static void logger(const char *line) {
    if (same(line,"rev: H4 factory resume")) ++fast;
}
static void advance(uint32_t delta) {
    // Original trials model a coarse scheduler. QUICK trials use the
    // requested intervals from the warning's release edge onwards.
    if (tick>=26 && tick<30 && scenario!=NO_OWNER) assert(delta==40 && owned);
    else if (delta!=100) assert(delta==50 && tick>=stop && tick<stop+10 && !owned && !held);
    if (tick>=(scenario==NO_START?31u:30u) && tick<=stop) assert(!owned && !held);
    if (scenario>=QUICK && tick>=stop) elapsed+=scenario==QUICK_DELAY && tick==stop+2 ? 500 : delta;
    ++tick; step=0;
}
static chs_t *start(const char *app,uint32_t abi) { return (chs_t *)&handle; }
static void done(chs_t *c) { assert(!owned && !held); }
static int poller(chs_t *c,struct chs_event *e) {
    memset(e,0,sizeof *e);
    ++step;
    if (tick==26 && step==1 && scenario!=NO_OWNER) {
        e->type=CHS_EV_OWNED; e->display=HUD; e->area=MAP; e->detail=CHS_KIND_BITMAP; return 1;
    }
    if (tick==30 && step==1) {
        e->type=CHS_EV_CAPS_CHANGED; e->detail=(uint8_t)(base+1); return 1;
    }
    if (tick==30 && step==2 && scenario!=NO_START) {
        e->type=CHS_EV_FACTORY; e->display=HUD; e->detail=1; return 1;
    }
    // chs_caps also drains events. Its free snapshot can arrive after
    // the last poll, with the broadcast still queued until next time.
    unsigned end=stop;
    if (scenario==QUEUED_END || scenario==QUEUED_OWNER || scenario==QUICK_QUEUED) end+=2;
    if (scenario==QUEUED_STALE) end+=3;
    if (tick==end && step==1 && scenario!=NO_RELEASE) {
        e->type=CHS_EV_CAPS_CHANGED; e->detail=(uint8_t)(base+2); return 1;
    }
    if (tick==stop+2 && step==1) {
        if (scenario==BUS_OFF) return CHS_E_NOSVC;
        if (scenario==RESTART) { e->type=CHS_EV_RESTARTED; return 1; }
        if (scenario==PREEMPT) { e->type=CHS_EV_PREEMPTED; e->display=HUD; return 1; }
        if (scenario==CAP_CHANGE) { e->type=CHS_EV_CAPS_CHANGED; e->detail=(uint8_t)(base+3); return 1; }
        if (scenario==REOPEN) { e->type=CHS_EV_FACTORY; e->display=HUD; e->detail=1; return 1; }
    }
    if ((scenario==AGAIN || scenario==QUICK_AGAIN) && tick==stop+4 && step==1) {
        e->type=CHS_EV_FACTORY; e->display=HUD; e->detail=1; return 1;
    }
    return 0;
}
static int caps(chs_t *c,struct chs_caps *v) {
    memset(v,0,sizeof *v);
    strcpy(v->family,"bmw-6wb");
    struct chs_display_caps *d=&v->display[HUD];
    unsigned first=scenario==START_TIMEOUT?36:31;
    int factory=tick>=first && tick<stop+(scenario==LATE?3:scenario==END_TIMEOUT?6:1);
    v->generation=tick<first ? base : factory ? base+1 : base+(scenario==UNEXPECTED_GENERATION?3:2);
    v->night=(scenario==NIGHT && returning()) || (scenario==MID_NIGHT && tick==60);
    d->installed=d->allowed=d->available=1;
    d->factory=factory && scenario!=NO_FACTORY_CAP;
    d->source=CHS_SRC_PROFILE;
    d->area[MAP].available=d->area[MAP].allowed=d->area[MAP].installed=CHS_KIND_BITMAP;
    for (int i=0;i<CHS_AREAS;++i) d->area[i].owner_level=d->factory ? 0 : 255;
    if (owned) {
        d->area[MAP].owner_level=1;
        strcpy(d->area[MAP].owner,APP);
    }
    if (scenario==OWNER && tick==stop+2) strcpy(d->area[CHS_AREA_GUIDANCE].owner,"carplay");
    if (scenario==QUEUED_OWNER && tick==stop+1) strcpy(d->area[CHS_AREA_GUIDANCE].owner,"carplay");
    if (scenario==QUICK_OWNER && tick==stop+4) strcpy(d->area[CHS_AREA_GUIDANCE].owner,"carplay");
    if (scenario==LEVEL && tick==stop+2) d->area[MAP].owner_level=1;
    if (scenario==OVERLAY && tick==stop+2) d->area[MAP].overlays=1;
    if (scenario==PERMISSION && tick==stop+3) d->area[MAP].allowed=0;
    if (scenario==PREVIOUS_APP && tick==stop+3) strcpy(d->area[MAP].owner,"carplay-video");
    return CHS_OK;
}
static int probe(chs_t *c,uint8_t d,uint8_t a,struct chs_bitmap_info *b) {
    if (scenario==LOST_PROBE && tick==stop+3) return CHS_E_PENDING;
    memset(b,0,sizeof *b);
    b->supported=1; b->source=CHS_SRC_MEASURED;
    b->extended.x=-66; b->extended.y=-27;
    b->extended.w=scenario==RESIZE && returning() ? 248:250;
    if ((scenario==LATE_GEOMETRY || scenario==QUICK_GEOMETRY) && tick==stop+4) b->extended.w=248;
    b->extended.h=116;
    return CHS_OK;
}
static int claim(chs_t *c,uint8_t d,uint8_t a,uint8_t k,uint32_t flags) {
    assert(!owned && held);
    if (tick>30 && !resumed_at) {
        resumed_at=tick;
        resumed_ms=(unsigned)now()-10000u-100u*stop;
    }
    owned=1;
    return CHS_OK;
}
static int release(chs_t *c,uint8_t d,uint8_t a) {
    assert(owned);
    owned=0;
    return CHS_OK;
}
static int bitmap(chs_t *c,uint8_t d,uint8_t a,const struct chs_bitmap *b) {
    assert(owned);
    if (tick>30 && !bitmap_at) {
        static u32 expected[M1_W*M1_H];
        if (scenario==BUSY && tick==resumed_at) return CHS_E_BUSY;
        bitmap_at=tick;
        int visible=scenario==FIRST_REV || scenario==QUEUED_END;
        m1_draw_visible(expected,2300,'2',"SPORT",layout(),scenario==NIGHT,visible);
        assert(!memcmp(expected,b->pixels,sizeof expected));
    }
    return CHS_OK;
}
int main(void) {
    struct cpa_chs chs={CHS_ABI,start,done,poller,caps,claim,release,NULL,probe,bitmap,NULL};
    struct cpa_host host={.abi=CPA_ADDON_ABI,.log=logger,.now_ms=now,.sleep_ms=advance,
        .running=running,.setting=setting,.route=route,.chs=&chs};
    for (scenario=NORMAL;scenario<COUNT;++scenario) {
        stop=scenario==SHORT ? 60 : scenario==TIMEOUT_HOLD ? 650 : scenario==NO_FACTORY_CAP ? 45 : 130;
        // H3 recorded 11.581 and 26.592 s of factory output. The worker
        // observes the transitions in 100 ms increments.
        if (scenario==FIRST_REV) stop=146;
        if (scenario==SECOND_REV) stop=296;
        if (scenario==NEAR_TIMEOUT) stop=629;
        base=scenario==WRAP ? 0xffffffffu:16;
        tick=step=fast=bitmap_at=resumed_at=elapsed=resumed_ms=source_offset=0;
        assert(cpa_addon_entry()->main(&host)==0);
        int eligible=scenario==NORMAL || scenario==LATE || scenario==WRAP || scenario==BUSY ||
                     scenario==FIRST_REV || scenario==SECOND_REV || scenario==MINI || scenario==DIGITAL ||
                     scenario==QUEUED_END || (scenario>=QUICK && scenario<=QUICK_QUEUED);
        if (fast!=(unsigned)eligible || resumed_at<stop+4 || (!eligible && resumed_at<stop+25))
            fprintf(stderr,"trial %d, resume %u after %u, fast %u\n",scenario,resumed_at,stop,fast);
        assert(fast==(unsigned)eligible);
        if (eligible) {
            unsigned queued=scenario==QUEUED_END || scenario==QUICK_QUEUED;
            assert(resumed_at==stop+(scenario==LATE?6u:4u+queued));
            if (scenario>=QUICK) assert(resumed_ms==(queued?300u:200u));
        } else assert(resumed_ms>=2500);
        assert(bitmap_at==resumed_at+(scenario==BUSY));
    }
    printf("PASS %d factory trials, delayed caps, wrap, priority, fresh data, active layouts and guarded resume\n",COUNT);
    for (scenario=QUICK;scenario<=QUICK_DIGITAL;++scenario) {
        for (source_offset=0;source_offset<100;++source_offset) {
            tick=step=fast=bitmap_at=resumed_at=elapsed=resumed_ms=0;
            assert(cpa_addon_entry()->main(&host)==0);
            assert(fast==1 && resumed_ms==200 && bitmap_at==resumed_at);
        }
    }
    puts("PASS 3 layouts x 100 telemetry phases, first claim and accepted frame at +200 ms including one poll for caps");
}
