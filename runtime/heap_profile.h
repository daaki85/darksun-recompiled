/* Included once per game, only by lift.py --heap-profile (Linux developer build).
 * Read the allocator after the guest call returns, on the game thread. */
#include <dlfcn.h>
#include <execinfo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

enum heap_op { OP_ALLOC, OP_FREE, OP_REALLOC, OP_OPEN, OP_CLOSE };

static unsigned word_at(const CPU *cpu, unsigned linear)
{
    return cpu->mem[linear] | ((unsigned)cpu->mem[linear + 1] << 8);
}

typedef struct {
    unsigned total, largest, pieces;
} Space;

static void add_piece(Space *space, unsigned paragraphs)
{
    unsigned bytes = paragraphs * 16;
    space->total += bytes;
    if (bytes > space->largest) space->largest = bytes;
    space->pieces++;
}

static int sample_space(const CPU *cpu, Space *heap, Space *dos)
{
    unsigned mcb = g_game->psp - 1;
    unsigned end = mcb + 1 + word_at(cpu, mcb * 16 + 3);
    unsigned vars = (g_game->psp + 0x10) * 16 + HEAP_VARS;
    unsigned first = word_at(cpu, vars), last = word_at(cpu, vars + 2);
    unsigned rover = word_at(cpu, vars + 4), seg = rover;
    if (end > 0xA000 || first > last || last >= end || (!first && last) ||
        (first && first < g_game->psp)) return 0;
    if (rover) {
        unsigned steps = 0;
        do {
            if (!first || seg < first || seg > last || ++steps > end - first) return 0;
            unsigned size = word_at(cpu, seg * 16);
            if (!size || seg + size > end || heap->total / 16 + size > end - first) return 0;
            add_piece(heap, size);
            seg = word_at(cpu, seg * 16 + 6);
        } while (seg != rover);
    }
    while (mcb < 0xA000) {
        unsigned addr = mcb * 16, sig = cpu->mem[addr];
        unsigned size = word_at(cpu, addr + 3);
        if ((sig != 'M' && sig != 'Z') || mcb + size + 1 > 0xA000) return 0;
        if (word_at(cpu, addr + 1) == 0) add_piece(dos, size);
        if (sig == 'Z') return 1;
        mcb += size + 1;
    }
    return 0;
}

static FILE *profile_log(void)
{
    static FILE *out;
    static int initialized;
    if (!initialized) {
        initialized = 1;
        const char *path = getenv("DS_HEAP_LOG");
        if (path && *path) {
            out = fopen(path, "w");
            if (!out) { perror(path); exit(EXIT_FAILURE); }
            setvbuf(out, NULL, _IOLBF, 0);
            fputs("us,op,size,old,old_block_bytes,result,map,region,combat,valid,heap_free,heap_largest,pieces,dos_free,dos_largest,dos_pieces,callers\n", out);
        }
    }
    return out;
}

static void record_call(FILE *out, CPU *cpu, const char *event, uint32_t size,
                        uint32_t old, unsigned old_bytes, uint32_t result, const char *probe)
{
    Space heap = {0}, dos = {0};
    int valid = sample_space(cpu, &heap, &dos);
    fprintf(out, "%" PRIu64 ",%s,%" PRIu32 ",%08" PRIX32 ",%u,%08" PRIX32 ",%u,%u,%u,%d,%u,%u,%u,%u,%u,%u,",
            host_us(), event, size, old, old_bytes, result, cpu->mem[MAP_FLAG], word_at(cpu, REGION),
            word_at(cpu, FIGHT_STATE), valid, heap.total, heap.largest,
            heap.pieces, dos.total, dos.largest, dos.pieces);
    /* Normal guest calls push FFFF as their return IP. Use the lifted functions on
     * the host stack to identify the callers, including the client of a guard wrapper. */
    void *frames[20];
    int n = backtrace(frames, 20), shown = 0;
    for (int i = 1; i < n && shown < 6; i++) {
        Dl_info info;
        if (!dladdr((char *)frames[i] - 1, &info) || !info.dli_sname) continue;
        const char *fn = strstr(info.dli_sname, "_fn_");
        if (fn && !strstr(fn, "_original") && strcmp(info.dli_sname, probe) != 0) {
            fprintf(out, "%s%.5s", shown ? "/" : "", fn + 4);
            shown++;
        }
    }
    fputc('\n', out);
}

static void profile_call(CPU *cpu, enum heap_op op, const char *probe, void (*original)(CPU *))
{
    FILE *out = profile_log();
    if (!out) { original(cpu); return; }
    const char *names[] = {"alloc", "free", "realloc", "open", "close"};
    uint32_t old = 0, size = 0;
    if (op == OP_FREE || op == OP_REALLOC) old = mem_read32(cpu, cpu->ss, (uint16_t)(cpu->sp + 4));
    if (op == OP_ALLOC || op == OP_OPEN || op == OP_REALLOC)
        size = mem_read32(cpu, cpu->ss, (uint16_t)(cpu->sp + (op == OP_REALLOC ? 8 : 4)));
    unsigned old_bytes = 0;
    if (old) {
        /* The guarded wrappers read this same size at pointer minus four. */
        unsigned header = (old >> 16) * 16 + (uint16_t)(old - 4);
        old_bytes = word_at(cpu, header) * 16;
    }
    int before = cpu->mem[MAP_FLAG];
    if (op == OP_CLOSE && before == 1)
        record_call(out, cpu, "before_close", 0, 0, 0, 0, probe);
    original(cpu);
    if ((op == OP_OPEN || op == OP_CLOSE) && before == cpu->mem[MAP_FLAG]) return;
    uint32_t result = (op == OP_ALLOC || op == OP_REALLOC) ? ((uint32_t)cpu->dx << 16) | cpu->ax : 0;
    record_call(out, cpu, names[op], size, old, old_bytes, result, probe);
}
