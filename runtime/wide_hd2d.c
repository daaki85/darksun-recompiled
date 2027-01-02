/* The tilted view: wide_hd2d.h says what it is. One OpenGL 3.3 context of its own behind a hidden window; the finished picture comes back
 * into the canvas, so the interface, the log and the pointer are laid over it as over the flat map.
 *
 * By ElWardoLoco, Preserver Engine project (MIT: tools/hd2d/LICENSE), with changes of ours. */
#include <SDL.h>
#include <SDL_opengl.h>
#include <SDL_opengl_glext.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wide_hd2d.h"
#include "wide_things.h"
#include "unpack_zlib.h"
#include "wide_hd2d_shaders.h"
#undef far                  /* (Windows' headers, which SDL_opengl.h brings, make the words far and near vanish) */
#undef near
#include "wide_light.h"
#include "gff_read.h"
#include "picture_unpack.h"

/* ---------------------------------------------------------------- the graphics card's own functions */
#define GLS(X) \
    X(PFNGLCREATESHADERPROC, CreateShader) X(PFNGLSHADERSOURCEPROC, ShaderSource) X(PFNGLCOMPILESHADERPROC, CompileShader) \
    X(PFNGLGETSHADERIVPROC, GetShaderiv) X(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog) X(PFNGLCREATEPROGRAMPROC, CreateProgram) \
    X(PFNGLATTACHSHADERPROC, AttachShader) X(PFNGLLINKPROGRAMPROC, LinkProgram) X(PFNGLGETPROGRAMIVPROC, GetProgramiv) \
    X(PFNGLUSEPROGRAMPROC, UseProgram) X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation) X(PFNGLUNIFORM1FPROC, Uniform1f) \
    X(PFNGLUNIFORM1IPROC, Uniform1i) X(PFNGLUNIFORM2FPROC, Uniform2f) X(PFNGLUNIFORM3FVPROC, Uniform3fv) X(PFNGLUNIFORM4FVPROC, Uniform4fv) \
    X(PFNGLUNIFORMMATRIX4FVPROC, UniformMatrix4fv) X(PFNGLACTIVETEXTUREPROC, ActiveTexture) X(PFNGLGENBUFFERSPROC, GenBuffers) \
    X(PFNGLBINDBUFFERPROC, BindBuffer) X(PFNGLBUFFERDATAPROC, BufferData) X(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays) \
    X(PFNGLBINDVERTEXARRAYPROC, BindVertexArray) X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray) \
    X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer) X(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers) \
    X(PFNGLVERTEXATTRIB1FPROC, VertexAttrib1f) X(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer) X(PFNGLFRAMEBUFFERTEXTURE2DPROC, FramebufferTexture2D) \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, CheckFramebufferStatus) X(PFNGLDRAWBUFFERSPROC, DrawBuffers) X(PFNGLDELETEBUFFERSPROC, DeleteBuffers) \
    X(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays) X(PFNGLBLENDEQUATIONPROC, BlendEquation)
#define DECLARE(T, N) static T p##N;
GLS(DECLARE)
/* OpenGL 1's calls are asked for too, and the program isn't linked with OpenGL: without it, it still starts, with the flat map. */
typedef void (APIENTRY *GlBindTexture)(GLenum, GLuint);
typedef void (APIENTRY *GlBlendFunc)(GLenum, GLenum);
typedef void (APIENTRY *GlClear)(GLbitfield);
typedef void (APIENTRY *GlClearColor)(GLclampf, GLclampf, GLclampf, GLclampf);
typedef void (APIENTRY *GlDeleteTextures)(GLsizei, const GLuint *);
typedef void (APIENTRY *GlDepthMask)(GLboolean);
typedef void (APIENTRY *GlDisable)(GLenum);
typedef void (APIENTRY *GlDrawArrays)(GLenum, GLint, GLsizei);
typedef void (APIENTRY *GlEnable)(GLenum);
typedef void (APIENTRY *GlGenTextures)(GLsizei, GLuint *);
typedef GLenum (APIENTRY *GlGetError)(void);
typedef const GLubyte *(APIENTRY *GlGetString)(GLenum);
typedef void (APIENTRY *GlPixelStorei)(GLenum, GLint);
typedef void (APIENTRY *GlReadBuffer)(GLenum);
typedef void (APIENTRY *GlReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
typedef void (APIENTRY *GlTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);
typedef void (APIENTRY *GlTexParameteri)(GLenum, GLenum, GLint);
typedef void (APIENTRY *GlTexSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *);
typedef void (APIENTRY *GlViewport)(GLint, GLint, GLsizei, GLsizei);
#define GL1(X) X(GlBindTexture, BindTexture) X(GlBlendFunc, BlendFunc) X(GlClear, Clear) X(GlClearColor, ClearColor) X(GlDeleteTextures, DeleteTextures) X(GlDepthMask, DepthMask) X(GlDisable, Disable) X(GlDrawArrays, DrawArrays) X(GlEnable, Enable) \
    X(GlGenTextures, GenTextures) X(GlGetError, GetError) X(GlGetString, GetString) X(GlPixelStorei, PixelStorei) X(GlReadBuffer, ReadBuffer) \
    X(GlReadPixels, ReadPixels) X(GlTexImage2D, TexImage2D) X(GlTexParameteri, TexParameteri) X(GlTexSubImage2D, TexSubImage2D) X(GlViewport, Viewport)
GL1(DECLARE)
#define glBindTexture pBindTexture
#define glBlendFunc pBlendFunc
#define glClear pClear
#define glClearColor pClearColor
#define glDeleteTextures pDeleteTextures
#define glDepthMask pDepthMask
#define glDisable pDisable
#define glDrawArrays pDrawArrays
#define glEnable pEnable
#define glGenTextures pGenTextures
#define glGetError pGetError
#define glGetString pGetString
#define glPixelStorei pPixelStorei
#define glReadBuffer pReadBuffer
#define glReadPixels pReadPixels
#define glTexImage2D pTexImage2D
#define glTexParameteri pTexParameteri
#define glTexSubImage2D pTexSubImage2D
#define glViewport pViewport

typedef struct { GLuint id; int slot; struct { char name[12]; GLint at; } uni[96]; int unis; } Prog;
typedef struct { GLuint fbo, color, depth, spot; int w, h; } Target;
typedef struct { GLuint vao, vbo, here; int count; } Shape;
typedef struct { float m[16]; } Mat;
typedef struct { float x, y, z; } V3;

static SDL_Window *hidden;
static SDL_GLContext context;
static int broken, camera = -1, night_on;
int hd2d_wanted(void)
{
    if (camera < 0) { const char *s = getenv("DS_HD2D"); camera = s ? atoi(s) % 6 : 0; s = getenv("DS_HD2D_NIGHT"); night_on = s && *s == '1'; }
    static int from = -1, tour;                 /* (for the tests: DS_HD2D_FROM=60 waits so many seconds; DS_HD2D_TOUR=8 goes on to the next camera every eight) */
    if (from < 0) { const char *s = getenv("DS_HD2D_FROM"); from = s ? atoi(s) : 0; s = getenv("DS_HD2D_TOUR"); tour = s ? atoi(s) : 0; }
    int now = (int)(SDL_GetTicks()/1000);
    if (now < from) return 0;
    if (tour) { static const int stops[] = {2, 0, 4, 1}; camera = stops[(now - from)/tour % 4]; }
    return camera > 0 && !broken;
}
int hd2d_offered(void) { const char *s = getenv("DS_HD2D"); return s && atoi(s) > 0; }
void hd2d_camera(int step) { hd2d_wanted(); camera = (camera + step + 6) % 6; fprintf(stderr, "[hd2d] camera %d\n", camera); }
void hd2d_night(void) { night_on = !night_on; }

static int bare(void) { static int b = -1; if (b < 0) b = getenv("DS_HD2D_CHECK") != NULL; return b; }
static int gl_ready(void)
{
    if (context) return 1;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    hidden = SDL_CreateWindow("hd2d", 0, 0, 16, 16, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    context = hidden ? SDL_GL_CreateContext(hidden) : NULL;
    if (!context) { fprintf(stderr, "[hd2d] no OpenGL 3.3 (%s): the flat map\n", SDL_GetError()); return 0; }
#define LOAD(T, N) if (!(p##N = (T)SDL_GL_GetProcAddress("gl" #N))) { fprintf(stderr, "[hd2d] no gl" #N "\n"); return 0; }
    GLS(LOAD)
    GL1(LOAD)
    fprintf(stderr, "[hd2d] %s, OpenGL %s\n", (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION));
    return 1;
}

static GLuint shader(GLenum kind, const char *body, const char *words)
{
    char head[400] = "#version 330\n", list[200];
    snprintf(list, sizeof list, "%s", words);
    for (char *w = strtok(list, " "); w; w = strtok(NULL, " ")) { size_t n = strlen(head); snprintf(head + n, sizeof head - n, "#define %s\n", w); }
    const char *parts[2] = {head, body};
    GLuint s = pCreateShader(kind);
    pShaderSource(s, 2, parts, NULL);
    pCompileShader(s);
    GLint ok;
    pGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[2000]; pGetShaderInfoLog(s, sizeof log, NULL, log); fprintf(stderr, "[hd2d] shader (%s): %s\n", words, log); broken = 1; }
    return s;
}
static Prog program(const char *vs, const char *fs, const char *words)
{
    Prog p = {pCreateProgram()};
    pAttachShader(p.id, shader(GL_VERTEX_SHADER, vs, words));
    pAttachShader(p.id, shader(GL_FRAGMENT_SHADER, fs, words));
    pLinkProgram(p.id);
    GLint ok;
    pGetProgramiv(p.id, GL_LINK_STATUS, &ok);
    if (!ok) { fprintf(stderr, "[hd2d] a program did not link (%s)\n", words); broken = 1; }
    return p;
}
static Prog *use(Prog *p) { pUseProgram(p->id); p->slot = 0; return p; }
static GLint at(Prog *p, const char *n)
{
    for (int i = 0; i < p->unis; i++) if (!strcmp(p->uni[i].name, n)) return p->uni[i].at;
    if (p->unis == 96) return pGetUniformLocation(p->id, n);
    snprintf(p->uni[p->unis].name, sizeof p->uni[0].name, "%s", n);
    return p->uni[p->unis++].at = pGetUniformLocation(p->id, n);
}
static void f1(Prog *p, const char *n, float v) { pUniform1f(at(p, n), v); }
static void i1(Prog *p, const char *n, int v) { pUniform1i(at(p, n), v); }
static void f2(Prog *p, const char *n, float a, float b) { pUniform2f(at(p, n), a, b); }
static void f3(Prog *p, const char *n, V3 v) { pUniform3fv(at(p, n), 1, &v.x); }
static void mat(Prog *p, const char *n, const Mat *m) { pUniformMatrix4fv(at(p, n), 1, GL_FALSE, m->m); }
static void tex(Prog *p, const char *n, GLuint t)
{
    GLint l = at(p, n);
    if (l < 0) return;
    pActiveTexture(GL_TEXTURE0 + (GLenum)p->slot);
    glBindTexture(GL_TEXTURE_2D, t);
    pUniform1i(l, p->slot++);
}

static GLuint texture(int w, int h, GLint inside, GLenum format, GLenum type, const void *data, int smooth)
{
    GLuint t;
    glGenTextures(1, &t);
    pActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, inside, w, h, 0, format, type, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
static Target target(int w, int h, int color, int depth, int spot)
{
    Target t = {.w = w, .h = h};
    GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1}, none = GL_NONE;
    pGenFramebuffers(1, &t.fbo);
    pBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    if (color) { t.color = texture(w, h, GL_RGBA16F, GL_RGBA, GL_FLOAT, NULL, 1); pFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.color, 0); }
    if (spot) { t.spot = texture(w, h, GL_RGBA32F, GL_RGBA, GL_FLOAT, NULL, 0); pFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, t.spot, 0); }
    if (depth) { t.depth = texture(w, h, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL, 0); pFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, t.depth, 0); }
    if (color) pDrawBuffers(spot ? 2 : 1, both); else { pDrawBuffers(1, &none); glReadBuffer(GL_NONE); }
    if (pCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { fprintf(stderr, "[hd2d] a %dx%d target failed\n", w, h); broken = 1; }
    return t;
}
static void into(const Target *t) { pBindFramebuffer(GL_FRAMEBUFFER, t->fbo); glViewport(0, 0, t->w, t->h); }

/* ---------------------------------------------------------------- the area */
typedef struct { float x, y, z, x0, x1, cz, out, pow; int entry; float d; int n; } Fire;
typedef struct { GLuint map, bump, even; int w, h, kind; uint8_t *dots; } Tex;
typedef struct { int tex, alpha, cast, low, sinks; Shape s; int *entry; Prog *lit, *shade; } Mesh;
typedef struct { int object, picture, x, y, cx, cy, w, h; } Entry;
enum { FIRE_SIZE = 96, FIRE_COLS = 16, FIRES = 12, FILES = 8, LAMPS = 24, LAMP_SIZE = 192, SKY_W = 128, SKY_H = 98, MAP_W = 2048, MAP_H = 1568, HIGH_W = 1024, HIGH_H = 784, SUN = 4096, SHEET = 2048, CARDS = HD_THINGS, VERTEX = 12 };
static struct {
    int region, sequel, texs, meshes, entries, fires, good;
    Tex tex[12]; Mesh mesh[24]; Entry *entry; uint8_t *here; Fire *fire;
    GLuint glow; Target above, env, sees; float *high; const uint8_t *lifted; uint8_t hot[256];
    uint8_t *file[FILES]; size_t length[FILES]; char path[FILES][1200];
    float wall;                                 /* how high the walls stand that go down before the leader */
} area = {.region = -1};

static Prog scene_card, shade_card, ghost, height, height_a, spot, copy, bright, gauss, bloom, tilt, finish, surround, fire_sees, lamp_sees, cast;
enum { LITS = 24 };                             /* (the words pick_up puts together make 20 at most) */
static Prog lit[LITS], shade[LITS]; static char lit_words[LITS][48]; static int lits;
static Shape cards, spots, whole;
static GLuint palette, map_palette, sky_squares, door_squares, falls, fire_light;
static Target lamp_reach, lamp_cast;
static Target sun, scene, no_depth, full[2], mips[5], mips_b[5], last8;
static int shown_w, shown_h, over;

static Shape shape(const float *v, int vertices, const int *sizes)
{
    Shape s = {.count = vertices};
    int stride = 0;
    for (const int *n = sizes; *n; n++) stride += *n;
    pGenVertexArrays(1, &s.vao); pBindVertexArray(s.vao);
    pGenBuffers(1, &s.vbo); pBindBuffer(GL_ARRAY_BUFFER, s.vbo);
    if (v) pBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)vertices*stride*4, v, GL_STATIC_DRAW);
    for (int i = 0, off = 0; sizes[i]; off += sizes[i++]) { pEnableVertexAttribArray((GLuint)i); pVertexAttribPointer((GLuint)i, sizes[i], GL_FLOAT, GL_FALSE, stride*4, (void *)(intptr_t)(off*4)); }
    return s;
}
static void refill(Shape *s, const float *v, int floats, int stride) { pBindBuffer(GL_ARRAY_BUFFER, s->vbo); pBufferData(GL_ARRAY_BUFFER, floats*4, v, GL_STREAM_DRAW); s->count = floats/stride; }
static void draw(const Shape *s, int from, int count) { if (count <= 0) return; pBindVertexArray(s->vao); glDrawArrays(GL_TRIANGLES, from, count); }
static void screen(void) { draw(&whole, 0, 3); }
static const int SCENE_IN[] = {3, 2, 3, 4, 0}, SPOT_IN[] = {3, 2, 4, 0}, ONE_IN[] = {1, 0};

static void opaque(void) { glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDisable(GL_BLEND); }
static void plain(void) { glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_BLEND); }

static void programs(void)
{
    if (whole.count) return;
    static const float zero[3];
    pVertexAttrib1f(4, 1);
    whole = shape(zero, 3, ONE_IN);
    cards = shape(NULL, 0, SCENE_IN); spots = shape(NULL, 0, SPOT_IN);
    scene_card = program(SceneVs, SceneFs, "ALPHA CARD"); shade_card = program(SceneVs, DepthFs, "ALPHA CARD"); ghost = program(SceneVs, GhostFs, "ALPHA CARD");
    height = program(SceneVs, HeightFs, "FROMABOVE"); height_a = program(SceneVs, HeightFs, "ALPHA FROMABOVE");
    spot = program(SpotVs, SpotFs, "");
#define POST(P, F) P = program(QuadVs, F, "")
    POST(copy, CopyFs); POST(bright, BrightFs); POST(gauss, GaussFs); POST(bloom, BloomFs); POST(tilt, TiltFs); POST(finish, FinishFs); POST(surround, SurroundFs); POST(fire_sees, FireSeesFs); POST(lamp_sees, LampSeesFs);
    cast = program(CastVs, CastFs, "");
    fire_light = texture(MAP_W, MAP_H, GL_R8, GL_RED, GL_UNSIGNED_BYTE, NULL, 1);
    sky_squares = texture(SKY_W, SKY_H, GL_R8, GL_RED, GL_UNSIGNED_BYTE, NULL, 0); door_squares = texture(SKY_W, SKY_H, GL_R8, GL_RED, GL_UNSIGNED_BYTE, NULL, 0);
    falls = texture(256, 16, GL_R32F, GL_RED, GL_FLOAT, NULL, 0);
    lamp_reach = target(6*LAMP_SIZE, 4*LAMP_SIZE, 1, 0, 0); lamp_cast = target(6*LAMP_SIZE, 4*LAMP_SIZE, 1, 0, 0);
    palette = texture(256, 1, GL_RGBA32F, GL_RGBA, GL_FLOAT, NULL, 0); map_palette = texture(256, 1, GL_RGBA32F, GL_RGBA, GL_FLOAT, NULL, 0);
    sun = target(SUN, SUN, 0, 1, 0);
}

static void put_down(void)
{
    for (int i = 0; i < area.texs; i++) { GLuint t[3] = {area.tex[i].map, area.tex[i].bump, area.tex[i].even}; glDeleteTextures(3, t); free(area.tex[i].dots); }
    for (int i = 0; i < area.meshes; i++) { GLuint b[2] = {area.mesh[i].s.vbo, area.mesh[i].s.here}; pDeleteBuffers(2, b); pDeleteVertexArrays(1, &area.mesh[i].s.vao); free(area.mesh[i].entry); }
    GLuint t[5] = {area.glow, area.env.color, area.sees.color, area.above.color, area.above.depth};
    glDeleteTextures(5, t); free(area.high);
    free(area.entry); free(area.here); free(area.fire);
    for (int i = 0; i < FILES; i++) SDL_free(area.file[i]);
    memset(&area, 0, sizeof area);
}

static void from_above(void)
{
    Target top = area.above;
    into(&top); opaque(); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    for (int i = 0; i < area.meshes; i++) { Mesh *m = &area.mesh[i]; Prog *p = use(m->alpha ? &height_a : &height); tex(p, "map", area.tex[m->tex].map); f1(p, "scaleY", 1); draw(&m->s, 0, m->s.count); }
    into(&area.env); plain(); tex(use(&surround), "t", top.color); screen();
}
static void surroundings(void)
{
    area.above = target(HIGH_W, HIGH_H, 1, 1, 0);
    area.env = target(HIGH_W, HIGH_H, 1, 0, 0);
    /* (how high the ground itself is, for whoever stands on it) */
    int steps = 0;
    for (int i = 0; i < area.meshes; i++) steps |= area.tex[area.mesh[i].tex].kind == 1 && !area.mesh[i].sinks;
    if (steps) {
        float *rgba = malloc((size_t)HIGH_W*HIGH_H*16);
        into(&area.above); opaque(); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        for (int i = 0; i < area.meshes; i++) { Mesh *m = &area.mesh[i]; if (area.tex[m->tex].kind == 2 || m->sinks) continue; Prog *p = use(m->alpha ? &height_a : &height); tex(p, "map", area.tex[m->tex].map); f1(p, "scaleY", 1); draw(&m->s, 0, m->s.count); }
        glReadPixels(0, 0, HIGH_W, HIGH_H, GL_RGBA, GL_FLOAT, rgba);
        area.high = malloc((size_t)HIGH_W*HIGH_H*4);
        for (int i = 0; i < HIGH_W*HIGH_H; i++) area.high[i] = rgba[i*4];
        free(rgba);
    }
    from_above();
    area.sees = target(FIRE_COLS*FIRE_SIZE, FIRE_SIZE*((area.fires + FIRE_COLS)/FIRE_COLS), 1, 0, 0);
    into(&area.sees);
    for (int i = 0; i < area.fires; i++) {
        Fire *f = &area.fire[i];
        f->n = i;
        glViewport(i%FIRE_COLS*FIRE_SIZE, i/FIRE_COLS*FIRE_SIZE, FIRE_SIZE, FIRE_SIZE);
        Prog *p = use(&fire_sees);
        float o[4] = {f->x0-3, f->x1+3, f->cz-10, f->cz+4};
        tex(p, "envT", area.env.color); f3(p, "F", (V3){f->x, f->y, f->z + f->out}); pUniform4fv(at(p, "O"), 1, o); screen();
    }
}

/* How high the ground is that the flat map shows at X, row FOOT: the foremost one that lies there. */
static float ground_high(float x, float foot)
{
    if (!area.high) return 0;
    int c = (int)x*HIGH_W/MAP_W;
    if (c < 0 || c >= HIGH_W) return 0;
    for (int up = 400; up > 0; up -= 2) {
        int r = ((int)foot + up)*HIGH_H/MAP_H;
        if (r < 0 || r >= HIGH_H) continue;
        float h = area.high[r*HIGH_W + c];
        if (h > 2 && fabsf(h - (float)up) <= 2) return h;
    }
    return 0;
}

int dos_host_path(const char *dos, char *out, size_t n, int must_exist);
/* An area's file: as it is (HD2A), or packed (HD2Z, its length, zlib's packing of it: tools/hd2d/make_areas.py). */
static uint8_t *area_file(const char *path, size_t *n)
{
    uint8_t *data = host_load(path, n); uint32_t whole;
    if (!data || *n < 8 || memcmp(data, "HD2Z", 4)) return data;
    memcpy(&whole, data + 4, 4);
    uint8_t *out = whole < 256u << 20 ? SDL_malloc(whole + 1) : NULL;
    if (out && !unpack_zlib(data + 8, *n - 8, out, whole)) { SDL_free(out); out = NULL; }
    SDL_free(data); *n = whole;
    return out;
}
const char *g_hd2d_dir;                         /* where the areas are (build.c's hd2d_areas) */
static int pick_up(int region, int sequel)
{
    if (area.region == region && area.sequel == sequel) return area.good;
    put_down(); area.region = region; area.sequel = sequel;
    const char *dir = getenv("DS_HD2D_DIR"); if (!dir) dir = g_hd2d_dir;
    char path[1200], *base = dir ? NULL : SDL_GetBasePath();
    snprintf(path, sizeof path, "%s%s/ds%d_%d.hda", base ? base : "", dir ? dir : "hd2d", sequel ? 2 : 1, region);
    SDL_free(base);
    size_t n; uint64_t from = SDL_GetPerformanceCounter();
    uint8_t *data = area_file(path, &n);
    if (!data) { fprintf(stderr, "[hd2d] no %s: this area stays flat\n", path); return 0; }
    const uint8_t *p = data;
    int head[7];
#define GET(TO, N) do { memcpy(TO, p, N); p += (N); } while (0)
    if (n < 32 || memcmp(p, "HD2A", 4)) { SDL_free(data); return 0; }
    p += 4; GET(head, sizeof head);
    if (head[3] > 12 || head[4] > 24) { SDL_free(data); return 0; }
    area.texs = head[3]; area.meshes = head[4]; area.entries = head[5]; area.fires = head[6];
    for (int i = 0; i < area.texs; i++) {
        int t[5]; GET(t, sizeof t);
        Tex *x = &area.tex[i]; size_t dots = (size_t)t[0]*t[1];
        x->w = t[0]; x->h = t[1]; x->kind = t[4];
        x->map = texture(t[0], t[1], GL_R8, GL_RED, GL_UNSIGNED_BYTE, p, 0);
        /* (the tops of walls on the map's first rows reach on past it: their stones go on, mirrored) */
        if (t[0] == MAP_W && t[1] >= MAP_H) glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_MIRRORED_REPEAT);
        if (t[0] == MAP_W && t[1] == MAP_H) { x->dots = malloc(dots); memcpy(x->dots, p, dots); }
        p += dots;
        if (t[2]) { x->bump = texture(t[0], t[1], GL_R8, GL_RED, GL_UNSIGNED_BYTE, p, 0); p += dots; }
        if (t[3]) { x->even = texture(t[0], t[1], GL_R8, GL_RED, GL_UNSIGNED_BYTE, p, 0); p += dots; }
    }
    area.wall = 0;
    for (int i = 0; i < area.meshes; i++) {
        int t[4]; GET(t, sizeof t);
        Mesh *m = &area.mesh[i]; Tex *x = &area.tex[t[0]];
        m->tex = t[0]; m->alpha = t[1]; m->cast = t[2] & 1; m->low = t[2] >> 1;
        for (int k = 0; k < t[3]*6; k++) { float v[12]; memcpy(v, p + (size_t)k*VERTEX*4, sizeof v); if (v[11] > .5f) { m->sinks = 1; if (v[1] > area.wall) area.wall = v[1]; } }
        if (x->kind == 2 && !m->sinks) for (int k = 0; k < t[3]; k++) {       /* (a folded thing's standing parts are told how high they go: SceneVs) */
            float v[6][VERTEX], low = 1e9f, high = -1e9f;
            memcpy(v, p + (size_t)k*6*VERTEX*4, sizeof v);
            for (int j = 0; j < 6; j++) { if (v[j][1] < low) low = v[j][1]; if (v[j][1] > high) high = v[j][1]; }
            for (int j = 0; j < 6 && high - low > 1; j++) if (v[j][10] < .5f) { v[j][9] = high; v[j][10] = -1; }
            memcpy((uint8_t *)p + (size_t)k*6*VERTEX*4, v, sizeof v);
        }
        m->s = shape((const float *)p, t[3]*6, SCENE_IN); p += (size_t)t[3]*6*VERTEX*4;
        pGenBuffers(1, &m->s.here); pBindBuffer(GL_ARRAY_BUFFER, m->s.here); pEnableVertexAttribArray(4); pVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, 4, NULL);
        m->entry = malloc((size_t)t[3]*4); GET(m->entry, (size_t)t[3]*4);
        int walls = m->sinks;                   /* (Wake's walls are pictures too: lit as walls, by the way they face) */
        for (int k = 0; k < t[3] && walls; k++) walls = m->entry[k] < 0;
        char words[48];
        snprintf(words, sizeof words, "%s%s%s%s", m->alpha ? "ALPHA " : "", x->kind == 2 && !walls ? "CARD " : x->bump ? "RELIEF " : "", x->even ? "EVEN " : "", x->kind == 0 ? "ONGROUND" : "");
        int k = 0;
        while (k < lits && strcmp(lit_words[k], words)) k++;
        if (k == lits && lits < LITS) { snprintf(lit_words[lits], sizeof lit_words[0], "%s", words); lit[lits] = program(SceneVs, SceneFs, words); shade[lits++] = program(SceneVs, DepthFs, words); }
        m->lit = &lit[k]; m->shade = &shade[k];
    }
    area.entry = malloc((size_t)area.entries*sizeof(Entry) + 1); GET(area.entry, (size_t)area.entries*sizeof(Entry));
    area.here = malloc((size_t)area.entries + 1); memset(area.here, 1, (size_t)area.entries);
    area.fire = calloc((size_t)area.fires + 1, sizeof(Fire));
    for (int i = 0; i < area.fires; i++) GET(&area.fire[i], 36);
    area.glow = texture(256, 196, GL_RGBA16F, GL_RGBA, GL_FLOAT, p, 1); p += 256*196*16;
    GET(area.hot, 256);
    SDL_free(data);
    for (int i = 0; i < area.meshes; i++) {
        Mesh *m = &area.mesh[i]; float *all = malloc((size_t)m->s.count*4);
        for (int k = 0; k < m->s.count; k++) all[k] = 1;
        pBindBuffer(GL_ARRAY_BUFFER, m->s.here); pBufferData(GL_ARRAY_BUFFER, m->s.count*4, all, GL_DYNAMIC_DRAW); free(all);
    }
    surroundings();
    char own[24]; snprintf(own, sizeof own, sequel ? "C:RGN%03X.GFF" : "C:RGN%02X.GFF", region);
    /* (the mod's copies first, in its folder, which the program has as D: they hold its own figures) */
    char its[24]; snprintf(its, sizeof its, sequel ? "D:RGN%03X2.GFF" : "D:RGN%02X.GFF", region);
    const char *from_files[FILES] = {its, sequel ? "D:OBJEX2.GFF" : "D:SEGOBJEX.GFF", sequel ? "D:GPLDAT2.GFF" : "D:GPLDATA.GFF", sequel ? "D:RESOURC2.GFF" : "D:RESOURCE.GFF",
                                     own, sequel ? "C:OBJEX.GFF" : "C:SEGOBJEX.GFF", "C:GPLDATA.GFF", "C:RESOURCE.GFF"};
    for (int i = 0; i < FILES; i++) if (dos_host_path(from_files[i], area.path[i], sizeof area.path[i], 1)) area.file[i] = host_load(area.path[i], &area.length[i]);
    fprintf(stderr, "[hd2d] area %d ready in %.0f ms: %d objects, %d flames\n", region, 1e3*(double)(SDL_GetPerformanceCounter()-from)/(double)SDL_GetPerformanceFrequency(), area.entries, area.fires);
    return area.good = !broken;
}

/* ---------------------------------------------------------------- the pictures of whoever moves, from the player's files as they come up */
enum { MARKS = 200 };                          /* (the sheet's last rows: what the game painted itself) */
typedef struct { uint32_t key; int x, y, w, h; } Pose;
static struct { Pose pose[2048]; int count, x, y, row, region; GLuint map; } sheet;

static const char *kind_of(int picture) { return picture & COMBAT_PICTURE ? "CBMP" : "BMP "; }

/* The party's pictures. The Loader draws them anew, under the same numbers, whenever somebody takes up or puts down a weapon, a shield or armor: it writes
 * the new one into another place of the mod's file and has the file's index name that (gff.CopyIndex). So the index's 8 bytes for each are read again a few
 * times a second, and a picture whose place has changed is read anew. */
typedef struct { int picture, file; long record; uint32_t at, n; uint8_t *data; } Worn;
static Worn worn[16];
static int worns, worn_region = -1;
static void worn_again(int all)
{
    static uint32_t looked;
    uint32_t now = SDL_GetTicks();
    if (!all && now - looked < 200) return;
    looked = now;
    for (int i = 0; i < worns; i++) {
        Worn *w = &worn[i];
        uint8_t place[8];
        FILE *f = fopen(area.path[w->file], "rb");
        if (!f) continue;
        if (!fseek(f, w->record, SEEK_SET) && fread(place, 1, 8, f) == 8 && (u32(place) != w->at || u32(place+4) != w->n) && u32(place+4) >= 10 && u32(place+4) < 1u << 22) {
            uint32_t n = u32(place+4);
            uint8_t *data = SDL_malloc(n);
            if (data && !fseek(f, (long)u32(place), SEEK_SET) && fread(data, 1, n, f) == n) {
                SDL_free(w->data);
                w->data = data; w->at = u32(place); w->n = n;
                for (int k = 0; k < sheet.count; k++) if (sheet.pose[k].key >> 8 == (uint32_t)w->picture) sheet.pose[k].key = UINT32_MAX;
                if (getenv("DS_HD2D_STATS")) fprintf(stderr, "[hd2d] the party's picture %d read again\n", w->picture);
            } else SDL_free(data);
        }
        fclose(f);
    }
}
static Bytes worn_picture(int picture)
{
    int region = area.region + 1000*area.sequel;
    if (worn_region != region) { for (int i = 0; i < worns; i++) SDL_free(worn[i].data); worns = 0; worn_region = region; }
    for (int i = 0; i < worns; i++) if (worn[i].picture == picture) return (Bytes){worn[i].data, worn[i].data ? worn[i].n : 0};
    for (int i = 0; i < FILES && worns < (int)(sizeof worn/sizeof *worn); i++) {
        Bytes r = area.file[i] ? entry_record((Bytes){area.file[i], area.length[i]}, kind_of(picture), (unsigned)picture & 0xFFFF, 1) : (Bytes){0};
        if (!r.data) continue;
        worn[worns++] = (Worn){.picture = picture, .file = i, .record = (long)(r.data - area.file[i])};
        worn_again(1);
        return (Bytes){worn[worns-1].data, worn[worns-1].data ? worn[worns-1].n : 0};
    }
    return (Bytes){0};
}

static const Pose *pose(int picture, int frame, int party)
{
    uint32_t key = (uint32_t)picture << 8 | (uint32_t)frame;
    if (sheet.region != area.region + 1000*area.sequel) { sheet.region = area.region + 1000*area.sequel; sheet.count = sheet.x = sheet.y = sheet.row = 0; }
    for (int i = 0; i < sheet.count; i++) if (sheet.pose[i].key == key) return &sheet.pose[i];
    if (sheet.count == 2048) sheet.count = sheet.x = sheet.y = sheet.row = 0;
    Pose *p = &sheet.pose[sheet.count++];
    *p = (Pose){.key = key};
    Bytes b = party ? worn_picture(picture) : (Bytes){0};
    p->key = key;                               /* (WORN_PICTURE lets go of older ones of this number, this one's place among them) */
    for (int i = 0; i < FILES && !b.data; i++) if (area.file[i]) b = entry((Bytes){area.file[i], area.length[i]}, kind_of(picture), (unsigned)picture & 0xFFFF, 1);
    if (b.n < 10 + 4u*(unsigned)frame || (unsigned)frame >= u16(b.data+4)) return p;
    unsigned from = u32(b.data + 6 + 4*frame);
    if (from >= b.n || b.n - from < 10) return p;
    const uint8_t *f = b.data + from;
    unsigned w = u16(f), h = u16(f+2);
    static uint8_t dots[512*512];
    int zeros = 0;
    if (!w || !h || w > 512 || h > 512) return p;
    memset(dots, 0, w*h);
    if (!(in_runs(f) ? unpack_runs : unpack_codes)(f, b.data + b.n, w, h, dots, &zeros) && in_runs(f)) return p;
    if (sheet.x + (int)w + 1 > SHEET) { sheet.x = 0; sheet.y += sheet.row; sheet.row = 0; }
    if (sheet.y + (int)h + 1 > SHEET - MARKS) { Pose keep = *p; sheet.count = 1; sheet.x = sheet.y = sheet.row = 0; p = sheet.pose; *p = keep; }
    if (!sheet.map) sheet.map = texture(SHEET, SHEET, GL_R8, GL_RED, GL_UNSIGNED_BYTE, NULL, 0);
    pActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, sheet.map); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, sheet.x, sheet.y, (GLsizei)w, (GLsizei)h, GL_RED, GL_UNSIGNED_BYTE, dots);
    p->x = sheet.x; p->y = sheet.y; p->w = (int)w; p->h = (int)h;
    sheet.x += (int)w + 1; if ((int)h + 1 > sheet.row) sheet.row = (int)h + 1;
    return p;
}

/* A picture the files didn't have as the area opened (the Loader may have been writing them): the mod's are read again, each missing picture's sake but twice, a second
 * apart. What is still missing is told in dsun.log, once. */
static const Pose *look_again(int picture, int frame, int party, const Pose *none)
{
    static struct { int picture, frame, tries; uint32_t at; } lost[64];
    static int losts, lost_region = -1;
    int region = area.region + 1000*area.sequel, i = 0;
    if (lost_region != region) { losts = 0; lost_region = region; }
    while (i < losts && (lost[i].picture != picture || lost[i].frame != frame)) i++;
    if (i == losts) {
        if (losts == 64) return none;
        lost[losts].picture = picture; lost[losts].frame = frame; lost[losts].tries = 0; lost[losts++].at = SDL_GetTicks();
    }
    if (lost[i].tries > 2 || SDL_GetTicks() - lost[i].at < 1000u*(unsigned)lost[i].tries) return none;
    if (lost[i].tries++ == 2) { fprintf(stderr, "[hd2d] no picture %d.%d for somebody in area %d: not drawn\n", picture, frame, area.region); return none; }
    for (int k = 0; k < 2; k++) {
        size_t n; uint8_t *data = area.file[k] ? host_load(area.path[k], &n) : NULL;
        if (data) { SDL_free(area.file[k]); area.file[k] = data; area.length[k] = n; }
    }
    worn_region = -1;
    for (int k = 0; k < sheet.count; k++) if (sheet.pose[k].key == ((uint32_t)picture << 8 | (uint32_t)frame)) sheet.pose[k].key = UINT32_MAX;
    return pose(picture, frame, party);
}

/* What the game painted over its picture itself (a splash, a bolt, a spell), each patch as a card: on the feet of whoever it lies over, else on its own lowest row. */
typedef struct { int x0, y0, x1, y1; } Patch;
enum { PATCHES = 24, CELL = 8 };
static int patches(const HdScene *s, Patch *out)
{
    static uint8_t on[25][40];
    static int todo[1000];
    int n = 0, any = 0;
    if (!s->mark) return 0;
    memset(on, 0, sizeof on);
    for (int i = 0; i < 64000; i++) if (s->mark[i]) on[i/320/CELL][i%320/CELL] = any = 1;
    if (!any) return 0;
    if (!sheet.map) sheet.map = texture(SHEET, SHEET, GL_R8, GL_RED, GL_UNSIGNED_BYTE, NULL, 0);
    pActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, sheet.map); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, SHEET - MARKS, 320, 200, GL_RED, GL_UNSIGNED_BYTE, s->mark);
    for (int from = 0; from < 1000 && n < PATCHES; from++) {
        if (!on[from/40][from%40]) continue;
        Patch p = {320, 200, 0, 0};
        int left = 0;
        todo[left++] = from; on[from/40][from%40] = 0;
        while (left) {
            int c = todo[--left], cy = c/40, cx = c%40;
            for (int y = cy*CELL; y < cy*CELL + CELL; y++) for (int x = cx*CELL; x < cx*CELL + CELL; x++) if (s->mark[y*320 + x]) {
                if (x < p.x0) p.x0 = x;
                if (y < p.y0) p.y0 = y;
                if (x >= p.x1) p.x1 = x+1;
                if (y >= p.y1) p.y1 = y+1;
            }
            for (int y = cy > 0 ? cy-1 : 0; y <= cy+1 && y < 25; y++) for (int x = cx > 0 ? cx-1 : 0; x <= cx+1 && x < 40; x++)
                if (on[y][x]) { on[y][x] = 0; todo[left++] = y*40 + x; }
        }
        out[n++] = p;
    }
    return n;
}

static int reach_stale;                         /* (what stops the lamps has changed) */
/* Which of the area's objects still stand where its file has them, and cards for all else the game draws. */
typedef struct { float x, z, w, high; } Feet;
static Feet feet[CARDS];
static uint8_t own[CARDS];                      /* (one of the party) */
static uint8_t jamb[CARDS];                     /* (a gate standing open: only the end of its wall) */
static int people, marked, unknown;
static float corner[CARDS*6*VERTEX];
/* A gate's leaf, all the way open, shows no more than the slanting end of the wall beside it. The wall throws that shadow itself. */
static int is_jamb(const HdThing *t, const Pose *p)
{
    if (t->object || !t->frame || p->w > 14 || p->h < 40) return 0;
    for (int k = 0; k < area.entries; k++) {
        const Entry *e = &area.entry[k];
        if (e->picture == t->picture && e->w > p->w && abs(e->cy + e->h - t->y - p->h) <= 2 && t->x >= e->cx - 2 && t->x + p->w <= e->cx + e->w + 2) return 1;
    }
    return 0;
}
/* One of the area's own that its 3D map has nowhere: somebody the game hasn't woken yet, whom it draws as it does a table, or what the mod put there since. Its
 * picture and its place from the games' files, as the game has them; 0 if they have none. */
static int as_drawn(const HdThing *t, HdThing *out)
{
    static struct { int object, region, dx, dy, picture; } seen[256];
    static int count;
    int k = 0;
    while (k < count && (seen[k].object != t->object || seen[k].region != area.region)) k++;
    if (k == count) {
        Bytes o = {0};
        for (int i = 0; i < FILES && !o.data; i++) if (area.file[i]) o = entry((Bytes){area.file[i], area.length[i]}, "OJFF", (unsigned)t->object, 1);
        if (count == 256) count = k = 0;
        seen[k].object = t->object; seen[k].region = area.region; seen[k].picture = -1; count++;
        if (o.data && o.n >= 14) { seen[k].dx = (int16_t)u16(o.data+2); seen[k].dy = (int16_t)u16(o.data+4); seen[k].picture = (int)u16(o.data+12); }
        else fprintf(stderr, "[hd2d] no thing %d in the files for area %d: not drawn\n", t->object, area.region);
    }
    if (seen[k].picture < 0) return 0;
    *out = *t;
    out->object = 0; out->picture = seen[k].picture; out->frame = 0;
    out->x = t->at_x - seen[k].dx; out->y = t->at_y - seen[k].dy - t->lift;
    return 1;
}
static void cast_cards(void)
{
    for (int k = 0, from = 0; k <= people; k++) if (k == people || jamb[k]) { if (k > from) draw(&cards, from*6, (k - from)*6); from = k + 1; }
}
static void stand(const HdScene *s)
{
    static uint8_t now[65536];
    int n = 0;
    people = unknown = 0;
    worn_again(0);
    if (area.entries > (int)sizeof now) return;
    memset(now, 0, sizeof now);
    for (int i = 0; i < s->things; i++) {
        const HdThing *t = &s->thing[i];
        int found = -1;
        for (int k = 0; k < area.entries && found < 0; k++) {
            const Entry *e = &area.entry[k];
            if (now[k]) continue;
            if (t->object > 0 ? e->object == t->object && e->x == t->at_x && e->y == t->at_y
                          : e->picture == t->picture && !t->frame && abs(e->cx - t->x) <= 1 && abs(e->cy - t->y) <= 1) found = k;
        }
        if (found >= 0) { now[found] = 1; continue; }
        HdThing own_place;
        if (t->object > 0) {
            if (!as_drawn(t, &own_place)) { unknown++; continue; }
            t = &own_place;
        }
        const Pose *p = pose(t->picture, t->frame, t->object < 0);
        if (!p->w) p = look_again(t->picture, t->frame, t->object < 0, p);
        if (!p->w || n == CARDS) { unknown++; continue; }
        float x0 = (float)t->x, x1 = x0 + (float)p->w, z = (float)t->foot + (float)(i & 255)*.004f, y1 = (float)(t->foot - t->y), y0 = y1 - (float)p->h;
        float u0 = (float)p->x/SHEET, u1 = (float)(p->x+p->w)/SHEET, v0 = (float)p->y/SHEET, v1 = (float)(p->y+p->h)/SHEET;
        if (y0 < -3) { z -= y0; y1 -= y0; y0 = 0; }     /* (a body: the game sorts it by another row than its lowest) */
        if (y0 < 0) y0 = 0;                     /* (a foot drawn below its own row stands on the ground, not in it) */
        float high = ground_high(x0 + (float)p->w/2, z);
        z += high; y0 += high; y1 += high;
        if (t->mirrored) { float q = u0; u0 = u1; u1 = q; }
        const float c[4][4] = {{x0, y0, u0, v1}, {x1, y0, u1, v1}, {x1, y1, u1, v0}, {x0, y1, u0, v0}};
        static const int six[6] = {0, 1, 2, 0, 2, 3};
        for (int k = 0; k < 6; k++) { const float *q = c[six[k]]; float v[VERTEX] = {q[0], q[1], z, q[2], q[3], 0, .8f, .6f, 0, 0, 0, 0}; memcpy(corner + (n*6 + k)*VERTEX, v, sizeof v); }
        own[n] = t->object < 0; jamb[n] = (uint8_t)is_jamb(t, p);
        feet[n++] = (Feet){x0 + (float)p->w/2, z, (float)p->w, high};
    }
    people = n;
    Patch patch[PATCHES];
    int all_patches = patches(s, patch);
    for (int i = 0; i < all_patches && n < CARDS; i++, n++) {
        Patch p = patch[i];
        float x0 = (float)(s->mark_x + p.x0), x1 = (float)(s->mark_x + p.x1), top = (float)(s->mark_y + p.y0), low = (float)(s->mark_y + p.y1), z = low;
        for (int k = 0; k < s->things; k++) { const HdThing *t = &s->thing[k]; if (t->object <= 0 && (float)t->foot > z && (float)t->foot < low + 48 && (float)t->x < x1 && (float)(t->x+t->w) > x0 && (float)t->y < low) z = (float)t->foot; }
        float y0 = z - low, y1 = z - top, u0 = (float)p.x0/SHEET, u1 = (float)p.x1/SHEET, v0 = (float)(SHEET - MARKS + p.y0)/SHEET, v1 = (float)(SHEET - MARKS + p.y1)/SHEET;
        const float c[4][4] = {{x0, y0, u0, v1}, {x1, y0, u1, v1}, {x1, y1, u1, v0}, {x0, y1, u0, v0}};
        static const int six[6] = {0, 1, 2, 0, 2, 3};
        for (int k = 0; k < 6; k++) { const float *q = c[six[k]]; float v[VERTEX] = {q[0], q[1], z + 1.5f, q[2], q[3], 0, .8f, .6f, 0, 0, 0, 0}; memcpy(corner + (n*6 + k)*VERTEX, v, sizeof v); }
    }
    marked = n - people;
    if (marked && getenv("DS_HD2D_STATS")) fprintf(stderr, "[hd2d] %d painted patches\n", marked);
    refill(&cards, corner, n*6*VERTEX, VERTEX);
    if (memcmp(now, area.here, (size_t)area.entries)) {
        memcpy(area.here, now, (size_t)area.entries);
        for (int i = 0; i < area.meshes; i++) {
            Mesh *m = &area.mesh[i]; float *all = malloc((size_t)m->s.count*4);
            for (int k = 0; k < m->s.count; k++) { int e = m->entry[k/6]; all[k] = e < 0 || now[e]; }
            pBindBuffer(GL_ARRAY_BUFFER, m->s.here); pBufferData(GL_ARRAY_BUFFER, m->s.count*4, all, GL_DYNAMIC_DRAW); free(all);
        }
        from_above(); reach_stale = 1;
    }
}

/* ---------------------------------------------------------------- the camera */
#define K 1.41421356f
static V3 add(V3 a, V3 b, float k) { return (V3){a.x + b.x*k, a.y + b.y*k, a.z + b.z*k}; }
static float dot3(V3 a, V3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static V3 cross(V3 a, V3 b) { return (V3){a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x}; }
static V3 norm(V3 a) { float l = 1/sqrtf(dot3(a, a)); return (V3){a.x*l, a.y*l, a.z*l}; }
static Mat times(Mat a, Mat b)                  /* (first A, then B) */
{
    Mat r;
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { float s = 0; for (int k = 0; k < 4; k++) s += a.m[i*4+k]*b.m[k*4+j]; r.m[i*4+j] = s; }
    return r;
}
static Mat look_at(V3 e, V3 r, V3 u, V3 f) { return (Mat){{r.x, u.x, -f.x, 0, r.y, u.y, -f.y, 0, r.z, u.z, -f.z, 0, -dot3(r, e), -dot3(u, e), dot3(f, e), 1}}; }
static Mat ortho(float l, float r, float b, float t, float n, float f) { return (Mat){{2/(r-l), 0, 0, 0, 0, 2/(t-b), 0, 0, 0, 0, -2/(f-n), 0, -(r+l)/(r-l), -(t+b)/(t-b), -(f+n)/(f-n), 1}}; }
static Mat frustum(float l, float r, float b, float t, float n, float f) { return (Mat){{2*n/(r-l), 0, 0, 0, 0, 2*n/(t-b), 0, 0, (r+l)/(r-l), (t+b)/(t-b), -(f+n)/(f-n), -1, 0, 0, -2*f*n/(f-n), 0}}; }

static const struct { const char *name; float pitch, fov, blur; int walls, parallel; } cameras[6] = {
    {0}, {"original angle, with depth", 45, 10, 0, 1, 0}, {"diorama", 38, 10, .6f, 1, 0}, {"diorama, no perspective", 38, 10, .6f, 1, 1},
    {"tactical", 60, 10, 0, 2, 0}, {"original angle, no perspective", 45, 10, 0, 0, 1}};
typedef struct { Mat vp; V3 eye, right, up, forward; float far_off, tall, span; } Camera;
static Camera shown;                            /* (the last picture's) */
/* (X: the middle it shows; EYE: how far its eye is off that, in parts of half the span, with the picture staying where it is) */
static Camera look(double x, double z, float span, float aspect, float eye)
{
    Camera c;
    float a = cameras[camera].pitch*(float)M_PI/180, high = span/aspect, si = sinf(a), co = cosf(a);
    if (cameras[camera].parallel) eye = 0;
    V3 on = {(float)x + eye*span/2, 0, (float)z*K};
    c.span = span;
    if (cameras[camera].parallel) {
        c.tall = 1/co; c.far_off = 2200; c.eye = add(on, (V3){0, si, co}, c.far_off); c.forward = norm((V3){0, -si, -co});
    } else {                                    /* (the straight lens: it looks level and its picture is shifted down, so what is upright stays upright) */
        c.tall = 1; c.far_off = high/2/tanf(cameras[camera].fov*(float)M_PI/360); c.eye = add(on, (V3){0, si, 1}, c.far_off); c.forward = (V3){0, 0, -1};
    }
    c.right = (V3){1, 0, 0}; c.up = cross(c.right, c.forward);
    Mat m = look_at(c.eye, c.right, c.up, c.forward);
    if (cameras[camera].parallel) c.vp = times(m, ortho(-span/2, span/2, -high/2, high/2, 1, 6000));
    else {
        float n = c.far_off - 900 > 10 ? c.far_off - 900 : 10, h = n*tanf(cameras[camera].fov*(float)M_PI/360), w = h*aspect;
        c.vp = times(m, frustum(-w*(1 + eye), w*(1 - eye), -h - si*n, h - si*n, n, c.far_off + 3000));
    }
    return c;
}
HdReach hd2d_reach(int w, int h, int map_w, int map_h)
{
    if (!hd2d_wanted()) return (HdReach){0};
    return hd_reach(cameras[camera].pitch, cameras[camera].fov, cameras[camera].parallel, (float)w, (float)h, (float)map_w, (float)map_h);
}

static float lin(float v) { return v <= .04045f ? v/12.92f : powf((v+.055f)/1.055f, 2.4f); }
static V3 rgb(int hex, float k) { return (V3){lin((float)(hex >> 16)/255)*k, lin((float)(hex >> 8 & 255)/255)*k, lin((float)(hex & 255)/255)*k}; }

static void sizes(int w, int h)
{
    int o = getenv("DS_HD2D_SMOOTH") ? atoi(getenv("DS_HD2D_SMOOTH")) : 2;
    if (o < 1 || o > 2) o = 2;
    if (shown_w == w && shown_h == h && over == o) return;
    shown_w = w; shown_h = h; over = o;         /* (it happens once: the canvas has one size) */
    scene = target(w*o, h*o, 1, 1, 1);
    no_depth = scene; pGenFramebuffers(1, &no_depth.fbo); pBindFramebuffer(GL_FRAMEBUFFER, no_depth.fbo); pFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, scene.color, 0);
    for (int i = 0; i < 2; i++) full[i] = target(w, h, 1, 0, 0);
    for (int i = 0, a = w/2, b = h/2; i < 5; i++, a /= 2, b /= 2) { mips[i] = target(a, b, 1, 0, 0); mips_b[i] = target(a, b, 1, 0, 0); }
    last8 = (Target){.w = w, .h = h}; pGenFramebuffers(1, &last8.fbo); pBindFramebuffer(GL_FRAMEBUFFER, last8.fbo);
    last8.color = texture(w, h, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, NULL, 0); pFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, last8.color, 0);
}

static struct { float x, y, by_leader, all_down, reach; } sinks;     /* (walls near the leader go down as far before him as they could hide him, or all of them) */
/* Walls go down from the row of squares before the leader's own on, so that none is half low; a new row comes over a tenth of a second. */
static void sink_to(float x, float y)
{
    static uint64_t last; uint64_t now = SDL_GetTicks64(); float row = floorf(y/16)*16, part = (float)(now - last)/110;
    last = now;
    if (fabsf(row - sinks.y) > 40 || part > 1) sinks.y = row; else sinks.y += (row - sinks.y)*part;
    sinks.x = x;
}
static void common(Prog *p, const Camera *c, const Mat *vp)
{
    mat(p, "vp", vp); f1(p, "scaleY", c->tall); f1(p, "yaw", 0); f1(p, "flatUv", 0); f2(p, "skC", sinks.x, sinks.y); f1(p, "skNear", sinks.by_leader); f1(p, "skAll", sinks.all_down); f1(p, "skFar", sinks.reach);
    tex(p, "pal", palette);
}
static float buf[(CARDS + FIRES)*6*9]; static int filled;
static void put_spot(V3 p, V3 r, V3 u, V3 c, float a)
{
    static const float six[6][2] = {{-1,-1},{1,-1},{1,1},{-1,-1},{1,1},{-1,1}};
    for (int i = 0; i < 6 && filled + 9 <= (int)(sizeof buf/sizeof *buf); i++) {
        V3 q = add(add(p, r, six[i][0]), u, six[i][1]);
        float v[9] = {q.x, q.y, q.z, six[i][0], six[i][1], c.x, c.y, c.z, a};
        memcpy(buf + filled, v, sizeof v); filled += 9;
    }
}
static int nearer(const void *a, const void *b) { float d = ((const Fire *)a)->d - ((const Fire *)b)->d; return d < 0 ? -1 : d > 0; }

/* The lamps nearest the middle of the picture, as the flat map has them: how far each goes (FALLS, a row a kind), what it reaches past the walls and shut doors, and the shadows
 * of what stands round it. */
static float lamp_p[LAMPS][4], lamp_q[LAMPS][4], lamp_c[LAMPS][3], lamp_in[LAMPS];
/* The light of fires by day, from the sheet of the area (wide_rich.h), when another has come. */
static void day_fires(const HdScene *s)
{
    static const uint8_t *was; static int region = -1;
    if (!s->fires || (s->fires == was && s->region == region)) return;
    uint8_t *dots = malloc((size_t)MAP_W*MAP_H);
    if (!dots) return;
    was = s->fires; region = s->region;
    for (size_t i = 0; i < (size_t)MAP_W*MAP_H; i++) dots[i] = s->fires[i*(size_t)s->fires_apart];
    pActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fire_light); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, MAP_W, MAP_H, GL_RED, GL_UNSIGNED_BYTE, dots);
    free(dots);
}
static const HdLight *lamp_of[LAMPS];
static int lamp_count;
typedef struct { const HdLight *of; float d; } LampNear;
static int lamp_nearer(const void *a, const void *b) { float d = ((const LampNear *)a)->d - ((const LampNear *)b)->d; return d < 0 ? -1 : d > 0; }
static void lamps(const HdScene *s, float cx, float cz)
{
    static LampNear near_[HD_LIGHTS];
    static float was[LAMPS][6];
    static uint8_t doors[SKY_W*SKY_H];
    static LightFall fall[16];
    static const uint8_t *was_sky;
    if (s->sky && s->sky != was_sky) { pActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, sky_squares); glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, SKY_W, SKY_H, GL_RED, GL_UNSIGNED_BYTE, s->sky); }
    was_sky = s->sky;
    /* (the shade painted into the ground is taken off it where the sky is, as on the flat map) */
    if (s->lift != area.lifted) {
        area.lifted = s->lift;
        for (int i = 0; i < area.texs; i++) {
            Tex *x = &area.tex[i];
            if (!x->dots) continue;
            uint8_t *dots = malloc((size_t)MAP_W*MAP_H); int n = 0;
            memcpy(dots, x->dots, (size_t)MAP_W*MAP_H);
            for (int k = 0; s->lift && s->sky && k < MAP_W*MAP_H; k++) if (s->lift[k] && dots[k] && dots[k] == s->ground[k] && s->sky[k/MAP_W/16*SKY_W + k%MAP_W/16]) { dots[k] = s->lift[k]; n++; }
            pActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, x->map); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, MAP_W, MAP_H, GL_RED, GL_UNSIGNED_BYTE, dots); free(dots);
            if (n && getenv("DS_HD2D_STATS")) fprintf(stderr, "[hd2d] %d dots of painted shade taken off\n", n);
        }
    }
    if (memcmp(doors, s->doors, sizeof doors)) {
        memcpy(doors, s->doors, sizeof doors); reach_stale = 1;
        pActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, door_squares); glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, SKY_W, SKY_H, GL_RED, GL_UNSIGNED_BYTE, doors);
    }
    int n = 0;
    for (int i = 0; i < s->lights && n < HD_LIGHTS; i++) { float dx = s->light[i].x - cx, dy = (s->light[i].y - cz)*1.2f; near_[n++] = (LampNear){&s->light[i], sqrtf(dx*dx + dy*dy) - (float)s->light[i].radius[0]}; }
    qsort(near_, (size_t)n, sizeof *near_, lamp_nearer);
    float edge = n > LAMPS ? near_[LAMPS].d : 1e8f;
    lamp_count = n < LAMPS ? n : LAMPS;
    float where[LAMPS][3];
    for (int i = 0; i < lamp_count; i++) {
        static HdLight hung[LAMPS];          /* (what hangs on a wall shines from in front of it, as on the flat map) */
        hung[i] = *near_[i].of;
        for (int down = 0; down < 4; down++) { int q = (int)hung[i].foot/16, c = (int)hung[i].x/16; if (q < 0 || q >= SKY_H || c < 0 || c >= SKY_W || !doors[q*SKY_W + c]) break; hung[i].foot = (float)((q+1)*16 + 1); }
        const HdLight *l = lamp_of[i] = &hung[i];
        float in = (edge - near_[i].d)/50, high = ground_high(l->x, l->foot), reach = (float)l->radius[0]*1.12f;
        LightFall *f = &fall[l->kind & 15];
        if (!f->reach || memcmp(f->radius, l->radius, 3) || memcmp(f->level, l->level, 3)) {
            float row[256];
            light_fall(f, l->radius, l->level);
            for (int d = 0; d < 256; d++) row[d] = d < LIGHT_REACH ? f->step[d*d] : 0;
            pActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, falls); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, l->kind & 15, 256, 1, GL_RED, GL_FLOAT, row);
        }
        in = lamp_in[i] = in < 0 ? 0 : in > 1 ? 1 : in;
        if (l->glow > reach) reach = l->glow;
        float burns = l->foot - l->y; if (burns < 20) burns = 20;      /* (carried or lying low: light goes over what is as low as a stool) */
        where[i][0] = l->x; where[i][1] = high + burns; where[i][2] = l->foot + high;
        const float P[4] = {l->x, l->y, l->foot + high, l->glow > 1 ? l->glow : 1}, Q[4] = {(float)(l->kind & 15), l->light*in, l->dark ? 2 : l->cool, reach};
        memcpy(lamp_p[i], P, sizeof P); memcpy(lamp_q[i], Q, sizeof Q); memcpy(lamp_c[i], l->rgb, sizeof l->rgb);
    }
    /* what each reaches: worked out again when it has moved, or a door has */
    plain();
    pBindFramebuffer(GL_FRAMEBUFFER, lamp_reach.fbo);
    for (int i = 0; i < lamp_count; i++) {
        const float now[6] = {where[i][0], where[i][1], where[i][2], lamp_q[i][3], (float)lamp_of[i]->wide, (float)area.region};
        if (!reach_stale && !memcmp(now, was[i], sizeof now)) continue;
        memcpy(was[i], now, sizeof now);
        float half = (float)lamp_of[i]->wide/2 + 3, o[4] = {now[0] - half, now[0] + half, now[2] - 12, now[2] + 5};
        glViewport(i%6*LAMP_SIZE, i/6*LAMP_SIZE, LAMP_SIZE, LAMP_SIZE);
        Prog *p = use(&lamp_sees); tex(p, "envT", area.env.color); tex(p, "doorT", door_squares); f3(p, "F", (V3){now[0], now[1], now[2]}); f1(p, "R", now[3]); pUniform4fv(at(p, "O"), 1, o); screen();
    }
    reach_stale = 0;
    /* ... and the shadows of people round it (things throw none, as on the flat map) */
    into(&lamp_cast); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); pBlendEquation(GL_MAX);
    for (int i = 0; i < lamp_count; i++) {
        if (lamp_of[i]->dark) continue;
        Prog *p = use(&cast); f3(p, "F", (V3){where[i][0], ground_high(lamp_of[i]->x, lamp_of[i]->foot), where[i][2]}); f1(p, "R", lamp_q[i][3]); f2(p, "tile", (float)(i%6), (float)(i/6));
        if (people) { f1(p, "deep", .6f); p->slot = 0; tex(p, "map", sheet.map); cast_cards(); }
    }
    pBlendEquation(GL_FUNC_ADD); opaque();
}

int hd2d_draw(const HdScene *s, uint32_t *rgba, int w, int h)
{
    if (!hd2d_wanted()) return 0;
    SDL_Window *was = SDL_GL_GetCurrentWindow(); SDL_GLContext had = SDL_GL_GetCurrentContext();
    if (!gl_ready()) { broken = 1; return 0; }
    SDL_GL_MakeCurrent(hidden, context);
    int ok = 0;
    programs();
    if (broken || !pick_up(s->region, s->sequel)) goto out;
    static int stats = -1; if (stats < 0) stats = getenv("DS_HD2D_STATS") != NULL;
    uint64_t t0 = SDL_GetPerformanceCounter();
    sizes(w, h);
    glDisable(GL_CULL_FACE);
    float colors[256][4], left = (s->hour[0] + s->hour[1] + s->hour[2])/3;
    int night = s->lit ? left < .8f : night_on || left < .55f;
    for (int map = 0; map < 2; map++) {
        const uint32_t *from = map ? s->map_colors : s->colors;
        for (int i = 0; i < 256; i++) {
            for (int k = 0; k < 3; k++) colors[i][k] = lin((float)(from[i] >> (16 - 8*k) & 255)/255);
            colors[i][3] = area.hot[i] ? 1 : s->lit && s->keeps[i] ? .85f : 0;
        }
        pActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, map ? map_palette : palette); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGBA, GL_FLOAT, colors);
    }
    stand(s);
    sinks.reach = 32 + floorf(area.wall);
    sinks.by_leader = cameras[camera].walls == 1 && !bare(); sinks.all_down = cameras[camera].walls == 2 && !bare(); sink_to(s->leader_x, s->leader_y);
    HdReach r = hd2d_reach(s->w, s->h, s->map_w, s->map_h);
    int shift = r.whole || cameras[camera].parallel;
    double cx = s->left + s->w/2. + s->push_x*(shift ? r.across : ((float)s->w - r.span)/2), cz = s->top + s->h/2. + r.rest + s->push_y*(s->push_y < 0 ? r.behind : r.before);
    Camera c = look(cx, cz, r.span, (float)w/(float)h, shift ? 0 : s->push_x);
    shown = c;
    float clock = (float)(SDL_GetTicks() % 1000000)*.096f;

    /* 1. from the sun's side: how far, no more. That is the shadows */
    float half = c.span*.75f > 520 ? c.span*.75f : 520, g = half*2/SUN;
    V3 to_sun = norm(s->lit && s->sun_on ? (V3){-s->lean*760, 760, -380*K} : (V3){-520, 760, -430});      /* (without the mod's clock as the painted shadows fall) */
    V3 from = add((V3){roundf((float)cx/g)*g, 0, roundf((float)cz*K/g)*g}, to_sun, 1016), away = {-to_sun.x, -to_sun.y, -to_sun.z};
    V3 side = norm(cross(away, (V3){0, 1, 0}));
    Mat sun_vp = times(look_at(from, side, cross(side, away), away), ortho(-half, half, -half, half, 10, 3000));
    into(&sun); opaque(); glClear(GL_DEPTH_BUFFER_BIT);
    for (int i = 0; i < area.meshes; i++) if (area.mesh[i].cast) {
        Mesh *m = &area.mesh[i]; Tex *x = &area.tex[m->tex]; Prog *p = use(m->shade);
        common(p, &c, &sun_vp); f1(p, "fEven", 1); tex(p, "map", x->map); tex(p, "evenT", x->even); draw(&m->s, 0, m->s.count);
    }
    if (people) { Prog *p = use(&shade_card); common(p, &c, &sun_vp); tex(p, "map", sheet.map); cast_cards(); }

    if (s->lit) { lamps(s, (float)cx, (float)cz); day_fires(s); }

    /* 2. the scene */
    float fire_at[FIRES][4]; V3 fire_color[FIRES]; int fires = 0;
    for (int i = 0; i < area.fires; i++) { float dx = area.fire[i].x - (float)cx, dz = (area.fire[i].z - (float)cz)*1.2f; int e = area.fire[i].entry; area.fire[i].d = e >= 0 && !area.here[e] ? 1e9f : sqrtf(dx*dx + dz*dz); }
    qsort(area.fire, (size_t)area.fires, sizeof *area.fire, nearer);
    float edge = area.fires > FIRES ? area.fire[FIRES].d : 1e8f, strong[FIRES];
    for (int i = 0; i < area.fires && i < FIRES && area.fire[i].d < 1e8f && !s->lit; i++) {
        Fire *f = &area.fire[i]; float k = 1 + .1f*sinf(clock*.11f + (float)f->n*3) + .06f*sinf(clock*.29f + (float)f->n*5), in = (edge - f->d)/60;
        strong[fires] = k *= in < 0 ? 0 : in > 1 ? 1 : in;
        fire_at[fires][0] = f->x; fire_at[fires][1] = f->y; fire_at[fires][2] = f->z + f->out; fire_at[fires][3] = (float)f->n;
        fire_color[fires++] = rgb(0xff8a3a, f->pow*k*(night ? 7.5f : 1.5f));
    }
    V3 back = rgb(night ? 0x05060c : 0x2a1a12, 1);
    into(&scene); opaque(); glClearColor(back.x, back.y, back.z, 0); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    float sky = night ? 1.55f : 1.35f, fill = night ? .75f : 1.15f;
    for (int n = 0, behind = 0; n <= area.meshes*2; n++) {        /* first what can hide a figure, then the low things, then the figures */
        int i = n < area.meshes*2 ? n%area.meshes : area.meshes;
        if (i < area.meshes && area.mesh[i].low != n/area.meshes) continue;
        Mesh *m = i < area.meshes ? &area.mesh[i] : NULL; Tex *x = m ? &area.tex[m->tex] : NULL;
        if (n >= area.meshes && !behind++ && people && !bare()) {      /* (only a wall or a tall thing hides somebody: not a friend in front, a table, grass or a cloud) */
            into(&no_depth); glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); Prog *p = use(&ghost); common(p, &c, &c.vp); tex(p, "map", sheet.map); tex(p, "depthT", scene.depth);
            for (int k = 0; k < people; k++) if (own[k]) draw(&cards, k*6, 6);
            glDepthMask(GL_TRUE); into(&scene); opaque();
        }
        if (!m && !(people + marked)) continue;
        Prog *p = use(m ? m->lit : &scene_card);
        common(p, &c, &c.vp); if (m) tex(p, "pal", map_palette);
        f1(p, "isFlat", (float)bare()); f1(p, "fEven", (float)!bare()); f1(p, "fAo", .85f); f1(p, "fGlow", 1); f1(p, "fBump", night ? 3.2f : 2.6f); f1(p, "fShadow", 1);
        f1(p, "gK", (night ? 1.5f : 1.2f)*(1 + .05f*sinf(clock*.05f) + .03f*sinf(clock*.13f)));
        f3(p, "eye", c.eye); f3(p, "fwd", c.forward); f3(p, "fogC", rgb(night ? 0x0a0d1c : 0xd9a878, 1)); f1(p, "fogNear", c.far_off*1.12f); f1(p, "fogFar", c.far_off*2.6f);
        f3(p, "skyC", rgb(night ? 0x4a5f9a : 0xffe9d2, sky)); f3(p, "groundC", rgb(night ? 0x2a3050 : 0xc7a48c, sky)); f3(p, "sunC", rgb(night ? 0x7f96d8 : 0xffd2a0, night ? 1.1f : 2));
        f3(p, "sunD", to_sun); f3(p, "fillC", rgb(night ? 0x4a5f9a : 0xffe9d2, fill)); f3(p, "fillD", norm((V3){-700, 520, 620}));
        mat(p, "sunVp", &sun_vp); i1(p, "fireN", fires); f1(p, "fireRows", (float)(area.sees.h/FIRE_SIZE));
        if (fires) { pUniform4fv(at(p, "fireP"), fires, fire_at[0]); pUniform3fv(at(p, "fireC"), fires, &fire_color[0].x); }
        tex(p, "map", m ? x->map : sheet.map); tex(p, "evenT", m ? x->even : 0); tex(p, "bumpT", m ? x->bump : 0);
        tex(p, "envT", area.env.color); tex(p, "glowT", area.glow); tex(p, "fireV", area.sees.color); tex(p, "sunT", sun.depth);
        f1(p, "lit", (float)s->lit);
        if (s->lit) {
            tex(p, "fireT", fire_light); f3(p, "dayFire", m && s->fires ? (V3){s->warm[0], s->warm[1], s->warm[2]} : (V3){0, 0, 0});     /* (people wear none, as on the flat map) */
            f1(p, "skyOn", s->sky != NULL); f1(p, "strong", s->sun_on ? (float)s->strength/5 : 1); f1(p, "shines", .9f); i1(p, "otherOn", s->other_on); i1(p, "lampN", lamp_count);
            f3(p, "hourC", (V3){s->hour[0], s->hour[1], s->hour[2]}); f3(p, "otherC", (V3){s->other[0], s->other[1], s->other[2]}); f3(p, "leftC", (V3){s->shade[0], s->shade[1], s->shade[2]});
            if (lamp_count) { pUniform4fv(at(p, "lampP"), lamp_count, lamp_p[0]); pUniform4fv(at(p, "lampQ"), lamp_count, lamp_q[0]); pUniform3fv(at(p, "lampC"), lamp_count, lamp_c[0]); }
            f1(p, "topLit", s->sequel); tex(p, "skyT", sky_squares); tex(p, "doorT", door_squares); tex(p, "fallT", falls); tex(p, "seeT", lamp_reach.color); tex(p, "castT", lamp_cast.color);
        }
        if (m) draw(&m->s, 0, m->s.count); else draw(&cards, 0, (people + marked)*6);
    }

    /* 3. what is seen through: spots under feet, the shine round flames, the shape of whoever stands behind a wall */
    GLenum first = GL_COLOR_ATTACHMENT0;
    pDrawBuffers(1, &first);
    glDepthMask(GL_FALSE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (int kind = 2; kind < 5; kind++) {      /* (the mod's marks on the floor: a thick ring, a thin one, a cross; dot by dot, as on the flat map) */
        filled = 0;
        for (int i = 0; i < s->marks; i++) {
            const HdMark *k = &s->floor[i];
            if (kind != (k->cross ? 4 : k->thick ? 2 : 3)) continue;
            float half_w = k->cross ? 2.5f : 15, half_h = k->cross ? 2.5f : 8;
            put_spot((V3){k->x + .5f, (ground_high(k->x, k->y) + .4f)*c.tall, (k->y + .5f + ground_high(k->x, k->y))*K}, (V3){half_w, 0, 0}, (V3){0, 0, half_h*K}, (V3){lin(k->rgb[0]), lin(k->rgb[1]), lin(k->rgb[2])}, k->strong);
        }
        if (!filled) continue;
        refill(&spots, buf, filled, 9);
        Prog *p = use(&spot); mat(p, "vp", &c.vp); f1(p, "toward", 2e-5f); i1(p, "kind", kind); draw(&spots, 0, filled/9);
    }
    filled = 0;
    for (int i = 0; i < people; i++) if (!jamb[i]) { float r = (feet[i].w*.8f + 4 < 30 ? feet[i].w*.8f + 4 : 30)/2; put_spot((V3){feet[i].x, (feet[i].high + .35f)*c.tall, (feet[i].z - 1)*K}, (V3){r, 0, 0}, (V3){0, 0, r*.62f*K}, (V3){0}, .62f); }
    int under = filled/9;
    for (int i = 0; i < fires; i++) { const Fire *f = &area.fire[i]; float r = (26 + 22*f->pow)/2, k = .5f + f->pow*.4f;
        put_spot((V3){f->x, f->y*c.tall, (f->z + 2.5f)*K}, (V3){c.right.x*r, c.right.y*r, c.right.z*r}, (V3){c.up.x*r, c.up.y*r, c.up.z*r}, rgb(0xff7a28, 1), (night ? .42f : .16f)*(k < 1 ? k : 1)*strong[i]); }
    for (int i = 0; s->lit && i < lamp_count; i++) { const HdLight *l = lamp_of[i]; float high = ground_high(l->x, l->foot), r = l->kind == 3 ? 12 : 34, a = l->halo/.16f*lamp_in[i];
        if (!l->dark && a > 0) put_spot((V3){l->x, (l->foot - l->y + high)*c.tall, (l->foot + high + 2.5f)*K}, (V3){c.right.x*r, c.right.y*r, c.right.z*r}, (V3){c.up.x*r, c.up.y*r, c.up.z*r}, (V3){lin(l->rgb[0]), lin(l->rgb[1]), lin(l->rgb[2])}, .3f*a); }
    if (filled && !bare()) {
        refill(&spots, buf, filled, 9);
        Prog *p = use(&spot); mat(p, "vp", &c.vp); f1(p, "toward", 2e-5f); i1(p, "kind", 0); draw(&spots, 0, under);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE); f1(p, "toward", 0); i1(p, "kind", 1); draw(&spots, under, filled/9 - under);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    pBindFramebuffer(GL_FRAMEBUFFER, scene.fbo); pDrawBuffers(2, both);

    /* 4. the whole picture: down to its size, the glow, the soft edges above and below, the screen's colors */
    plain();
    into(&full[0]); tex(use(&copy), "t", scene.color); screen();
    GLuint src = full[0].color; int cur = 0;
    for (int i = 0; i < 5 && !bare(); i++) {
        into(&mips[i]); Prog *p = use(i ? &copy : &bright); tex(p, "t", src); if (!i) f1(p, "thr", night ? .95f : 1.35f); screen(); src = mips[i].color;
        into(&mips_b[i]); p = use(&gauss); tex(p, "t", mips[i].color); f2(p, "dir", 1.f/(float)mips[i].w, 0); i1(p, "n", 6 + 4*i); screen();
        into(&mips[i]); p = use(&gauss); tex(p, "t", mips_b[i].color); f2(p, "dir", 0, 1.f/(float)mips[i].h); i1(p, "n", 6 + 4*i); screen();
    }
    if (!bare()) { into(&full[1]); Prog *p = use(&bloom); f1(p, "k", night ? .45f : .4f); tex(p, "t", full[0].color); const char *b[5] = {"b0", "b1", "b2", "b3", "b4"}; for (int i = 0; i < 5; i++) tex(p, b[i], mips[i].color); screen(); cur = 1; }
    if (cameras[camera].blur > 0 && !bare()) for (int i = 0; i < 2; i++, cur = 1-cur) {
        into(&full[1-cur]); Prog *p = use(&tilt); f1(p, "a", cameras[camera].blur*(float)h/700); f2(p, "dir", i ? 0 : 1.f/(float)w, i ? 1.f/(float)h : 0); tex(p, "t", full[cur].color); screen();
    }
    into(&last8); { Prog *p = use(&finish); f1(p, "edge", bare() ? 0 : .75f); tex(p, "t", full[cur].color); screen(); }
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    static uint32_t *up; if (!up) up = malloc((size_t)w*(size_t)h*4);
    uint64_t t1 = SDL_GetPerformanceCounter();
    glReadPixels(0, 0, w, h, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, up);
    for (int y = 0; y < h; y++) {               /* (the card counts rows from below) */
        uint32_t *to = rgba + (size_t)y*w; const uint32_t *of = up + (size_t)(h-1-y)*w;
        if (s->dim) for (int x = 0; x < w; x++) to[x] = 0xFF000000 | (of[x] >> 1 & 0x7F7F7F);
        else for (int x = 0; x < w; x++) to[x] = 0xFF000000 | of[x];
    }
    ok = !broken;
    if (stats) {
        static double sum, most; static int n; double f = 1e3/(double)SDL_GetPerformanceFrequency(), ms = (double)(SDL_GetPerformanceCounter()-t0)*f;
        sum += ms; if (ms > most) most = ms;
        if (++n == 10) { fprintf(stderr, "[hd2d] %s: %.1f ms a picture, %.1f at most (%.1f of the last here, not on the card); %d cards, %d unknown\n", cameras[camera].name, sum/n, most, (double)(t1-t0)*f, people, unknown); n = 0; sum = most = 0; }
    }
    GLenum e = glGetError();
    static int told; if (e && !told) { told = 1; fprintf(stderr, "[hd2d] OpenGL error %x\n", e); }
out:
    SDL_GL_MakeCurrent(was, had);
    return ok;
}

int hd2d_spot(int wx, int wy, float *x, float *y)
{
    if (!context || !scene.fbo || !area.good || wx < 0 || wy < 0 || wx >= shown_w || wy >= shown_h) return 0;
    SDL_Window *was = SDL_GL_GetCurrentWindow(); SDL_GLContext had = SDL_GL_GetCurrentContext();
    SDL_GL_MakeCurrent(hidden, context);
    float v[4] = {0};
    pBindFramebuffer(GL_FRAMEBUFFER, scene.fbo);
    glReadBuffer(GL_COLOR_ATTACHMENT1);
    glReadPixels(wx*over + over/2, (shown_h-1-wy)*over + over/2, 1, 1, GL_RGBA, GL_FLOAT, v);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    SDL_GL_MakeCurrent(was, had);
    *x = v[0]; *y = v[1];
    return v[3] > .5f;
}

int hd2d_place(float x, float y, float foot, int *wx, int *wy)
{
    const float at[4] = {x, (foot - y)*shown.tall, foot*K, 1};
    float r[4] = {0};
    if (!context || !area.good || shown.tall == 0) return 0;
    for (int k = 0; k < 4; k++) for (int i = 0; i < 4; i++) r[k] += shown.vp.m[i*4 + k]*at[i];
    if (r[3] <= 0) return 0;
    *wx = (int)roundf((r[0]/r[3] + 1)/2*(float)shown_w);
    *wy = (int)roundf((1 - r[1]/r[3])/2*(float)shown_h);
    return 1;
}
