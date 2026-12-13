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

unsigned thing_pose(Things g, unsigned n)
{
    unsigned at = thing_at(g, n);
    unsigned slot = g.ravager ? 0x10 : 0x0F, picture = g.ravager ? 0x19 : 0x18;
    unsigned pose = mem_read16(g.cpu, g.ds, at+slot);
    for (unsigned k = 2; k < 5; k++) pose = pose*31 + mem_read8(g.cpu, g.ds, at+slot+k);
    return pose*31 + mem_read16(g.cpu, g.ds, at+picture);
}
