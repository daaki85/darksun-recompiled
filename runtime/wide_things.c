#include "wide_things.h"

DrawList draw_list(Things g)
{
    unsigned list = g.ravager ? 0x67B7 : 0x6690;
    unsigned off = mem_read16(g.cpu, g.ds, list), seg = mem_read16(g.cpu, g.ds, list+2);
    unsigned count = mem_read16(g.cpu, g.ds, g.ravager ? 0x264E : 0x1F72);
    return (DrawList){off, seg, count};
}

unsigned thing_at(Things g, unsigned n)
{
    return g.ravager ? RAV_THINGS + n*RAV_THING_SIZE : SL_THINGS + n*SL_THING_SIZE;
}

unsigned thing_picture(Things g, unsigned n) { return mem_read16(g.cpu, g.ds, thing_at(g, n) + (g.ravager ? 0x19 : 0x18)); }

unsigned thing_shown(Things g, unsigned n)
{
    enum { ATTACKS = 0x04 };
    unsigned picture = thing_picture(g, n);
    if (!(mem_read8(g.cpu, g.ds, thing_at(g, n)) & ATTACKS)) return picture;
    return g.ravager ? picture | COMBAT_PICTURE : picture + 1;
}

unsigned thing_frame(Things g, unsigned n) { return mem_read8(g.cpu, g.ds, thing_at(g, n) + (g.ravager ? 0x12 : 0x11)); }

unsigned thing_pose(Things g, unsigned n)
{
    unsigned at = thing_at(g, n);
    unsigned slot = g.ravager ? 0x10 : 0x0F;
    unsigned pose = mem_read16(g.cpu, g.ds, at+slot);
    for (unsigned k = 2; k < 5; k++) pose = pose*31 + mem_read8(g.cpu, g.ds, at+slot+k);
    return pose*31 + thing_picture(g, n);
}

ThingRest thing_rest(Things g, unsigned n)
{
    enum { SHOWN = 0x10, RUNNING = 0x01, IDLE = 0x08, SCRIPTS = 64 };
    unsigned at = thing_at(g, n), script = g.ravager ? 0x16 : 0x15, slots = g.ravager ? 0x6577 : 0x6450;
    unsigned flags = mem_read8(g.cpu, g.ds, at);
    if (flags == 0xFF || !(flags & SHOWN)) return (ThingRest){THING_NOWHERE, 0, 0};
    if (flags & RUNNING) return (ThingRest){THING_BUSY, 0, 0};
    int slot = (int16_t)mem_read16(g.cpu, g.ds, at+script);     /* (below 0: its script isn't in memory) */
    if (slot <= 0 || slot >= SCRIPTS) return (ThingRest){THING_STILL, 0, 0};
    unsigned off = mem_read16(g.cpu, g.ds, slots+9*slot+3), seg = mem_read16(g.cpu, g.ds, slots+9*slot+5);
    unsigned step = mem_read8(g.cpu, g.ds, at+script+2), wait = mem_read8(g.cpu, seg, off+8*step+1);
    if (!seg || !(mem_read8(g.cpu, seg, off+8*step+2) & IDLE)) return (ThingRest){THING_STILL, 0, 0};
    while (step && mem_read8(g.cpu, seg, off+8*(step-1)+2) & IDLE) step--;
    /* (the wait: 96ths of a second, above 99 ten times that) */
    return (ThingRest){THING_IDLE, mem_read16(g.cpu, g.ds, slots+9*slot+1) << 8 | step, (wait > 99 ? (wait-99)*10 : wait) * 1000 / 96};
}

ThingPlace thing_place(Things g, unsigned n)
{
    unsigned at = thing_at(g, n), size = g.ravager ? 0x13 : 0x12;
    return (ThingPlace){(int16_t)mem_read16(g.cpu, g.ds, at+3), (int16_t)mem_read16(g.cpu, g.ds, at+5),
                        mem_read8(g.cpu, g.ds, at+size), mem_read8(g.cpu, g.ds, at+size+1)};
}

ThingPlace thing_listed(Things g, unsigned n, int x, int y, int lift, unsigned flags)
{
    enum { ELSEWHERE = 0x20 };
    ThingPlace p = thing_place(g, n);
    unsigned at = thing_at(g, n);
    if (!(flags & ELSEWHERE)) return p;
    p.x = x - mem_read8(g.cpu, g.ds, at+7);
    p.y = y - (g.ravager ? (int16_t)mem_read16(g.cpu, g.ds, at+8) : mem_read8(g.cpu, g.ds, at+8)) - lift;
    return p;
}
