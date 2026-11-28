// Throwaway spike: read-only 3D view of the live map. See docs/view3d-spike.md.
//
// Reads CE's own structures every frame (the square-tile grid, the object list,
// the art cache, the game palette) and draws them in a second SDL window with
// its own OpenGL 3.3 core context. It never writes to the game's state.
//
// Content-agnostic on purpose: no map names, FIDs or art lists are hardcoded.
// Everything comes from the generic engine structures (square tiles, objects,
// their FIDs and the active palette), so it works for any content CE runs.

#ifdef F2_VIEW3D

#include "view3d.h"
#include "svga.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "animation.h"
#include "art.h"
#include "combat.h"
#include "color.h"
#include "critter.h"
#include "debug.h"
#include "item.h"
#include "lodepng.h"
#include "light.h"
#include "map.h"
#include "object.h"
#include "player_commands.h"
#include "scripts.h"
#include "text_font.h"
#include "tile.h"

namespace fallout {

// ---------------------------------------------------------------------------
// Minimal GL 3.3 loader (everything through SDL_GL_GetProcAddress).
// ---------------------------------------------------------------------------

typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef unsigned int GLenum;
typedef unsigned int GLbitfield;
typedef float GLfloat;
typedef char GLchar;
typedef unsigned char GLboolean;
typedef ptrdiff_t GLsizeiptr;

#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_DEPTH_BUFFER_BIT 0x100
#define GL_DEPTH_TEST 0xB71
#define GL_TEXTURE_2D 0xDE1
#define GL_RGBA 0x1908
#define GL_RGBA8 0x8058
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FLOAT 0x1406
#define GL_TRIANGLES 4
#define GL_ARRAY_BUFFER 0x8892
#define GL_STREAM_DRAW 0x88E0
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_INFO_LOG_LENGTH 0x8B84
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_NEAREST 0x2600
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_PACK_ALIGNMENT 0xD05
#define GL_UNPACK_ALIGNMENT 0xCF5
#define GL_VERSION 0x1F02
#define GL_RENDERER 0x1F01
#define GL_CULL_FACE 0xB44
#define GL_BLEND 0xBE2

#define GL_FUNCS(X)                                                                                         \
    X(void, glClear, (GLbitfield))                                                                          \
    X(void, glClearColor, (GLfloat, GLfloat, GLfloat, GLfloat))                                             \
    X(void, glEnable, (GLenum))                                                                             \
    X(void, glFrontFace, (GLenum))                                                                          \
    X(void, glBlendFunc, (GLenum, GLenum))                                                                  \
    X(void, glDepthMask, (GLboolean))                                                                       \
    X(void, glDisable, (GLenum))                                                                            \
    X(void, glViewport, (GLint, GLint, GLsizei, GLsizei))                                                   \
    X(void, glGenTextures, (GLsizei, GLuint*))                                                              \
    X(void, glDeleteTextures, (GLsizei, const GLuint*))                                                     \
    X(void, glBindTexture, (GLenum, GLuint))                                                                \
    X(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*))     \
    X(void, glTexParameteri, (GLenum, GLenum, GLint))                                                       \
    X(void, glPixelStorei, (GLenum, GLint))                                                                 \
    X(void, glDrawArrays, (GLenum, GLint, GLsizei))                                                         \
    X(void, glReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*))                          \
    X(const unsigned char*, glGetString, (GLenum))                                                          \
    X(void, glGenBuffers, (GLsizei, GLuint*))                                                               \
    X(void, glBindBuffer, (GLenum, GLuint))                                                                 \
    X(void, glBufferData, (GLenum, GLsizeiptr, const void*, GLenum))                                        \
    X(void, glGenVertexArrays, (GLsizei, GLuint*))                                                          \
    X(void, glBindVertexArray, (GLuint))                                                                    \
    X(void, glVertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void*))                \
    X(void, glEnableVertexAttribArray, (GLuint))                                                            \
    X(GLuint, glCreateShader, (GLenum))                                                                     \
    X(void, glShaderSource, (GLuint, GLsizei, const GLchar* const*, const GLint*))                          \
    X(void, glCompileShader, (GLuint))                                                                      \
    X(void, glGetShaderiv, (GLuint, GLenum, GLint*))                                                        \
    X(void, glGetShaderInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*))                                       \
    X(GLuint, glCreateProgram, (void))                                                                      \
    X(void, glAttachShader, (GLuint, GLuint))                                                               \
    X(void, glLinkProgram, (GLuint))                                                                        \
    X(void, glGetProgramiv, (GLuint, GLenum, GLint*))                                                       \
    X(void, glGetProgramInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*))                                      \
    X(void, glUseProgram, (GLuint))                                                                         \
    X(GLint, glGetUniformLocation, (GLuint, const GLchar*))                                                 \
    X(void, glUniformMatrix4fv, (GLint, GLsizei, GLboolean, const GLfloat*))                                \
    X(void, glUniform1i, (GLint, GLint))                                                                    \
    X(void, glUniform1f, (GLint, GLfloat))                                                                  \
    X(void, glUniform3f, (GLint, GLfloat, GLfloat, GLfloat))

#define X(ret, name, args) static ret(*v3_##name) args = nullptr;
GL_FUNCS(X)
#undef X

static bool v3LoadGl()
{
#define X(ret, name, args)                                                  \
    v3_##name = reinterpret_cast<ret(*) args>(SDL_GL_GetProcAddress(#name)); \
    if (v3_##name == nullptr) {                                             \
        debugPrint("VIEW3D: missing GL function %s\n", #name);              \
        return false;                                                       \
    }
    GL_FUNCS(X)
#undef X
    return true;
}

// ---------------------------------------------------------------------------
// Constants: world units.
//
// World: x to the right, y up, z toward the original camera (down the map).
// The ground plane comes from the engine's own square-tile lattice: one square
// tile step along a column is the screen vector (48,-12), along a row (32,24);
// a square is 2 world units (= 2 hexes) wide, so 1 world unit = 1 hex.
// Heights: kPx = 24 screen pixels = 1 unit, so a 60 px critter is 2.5 units.
// ---------------------------------------------------------------------------

static const float kPx = 24.0f;
static const float kWallHeight = 4.0f; // about 1.6 player heights
static const float kEyeHeight = 2.2f;
static const float kRoofShiftPx = 96.0f; // CE draws roofs 96 px above the floor

struct Vertex {
    float x, y, z, u, v, shade;
};

struct Tex {
    GLuint id = 0;
    int w = 0;
    int h = 0;
    int xOff = 0;
    int yOff = 0;
    bool translucent = false;
    std::vector<unsigned char> alpha; // w*h alpha, for picking
    GLuint avgId = 0; // 1x1 texture with the sprite's average colour (wall caps)
};

struct Cam {
    float x = 0, y = kEyeHeight, z = 0;
    float yaw = 0; // radians, angle in the x/z plane of the look direction
    float pitch = 0;
};

static SDL_Window* gWin = nullptr;
static SDL_GLContext gCtx = nullptr;
static Uint32 gWinId = 0;
static std::unordered_set<GLuint> gTranslucent; // stipple/shadow art, drawn blended last
static GLuint gProg = 0, gVao = 0, gVbo = 0, gWhiteTex = 0;
static GLint gUMvp = -1;
static GLuint gSkyProg = 0, gSkyVao = 0;
static float gFwdV[3], gRightV[3], gUpV[3];
static float gFloorRatio = 0;
static int gElevCount = 0;
static int gBlockedDirs = 0;
static float gHourOv = -1.0f; // debug hour override (hours, 0..24), <0 = live game clock
static std::unordered_map<uint64_t, Tex> gTex;
static Cam gCam;
static bool gFree = false;
static bool gRoofs = false;
static bool gKeys[SDL_NUM_SCANCODES];
static bool gLook = false; // right button held
static bool gReloadHint = true;
static int gW = 1280, gH = 720;
static double gFrameMsSum = 0;
static int gFrameCount = 0;
static int gShotIndex = 0;
static std::string gShotDir = ".";
static Uint64 gLastTicks = 0;

// Auto mode (F2_VIEW3D_AUTO=<dir>): opens the window by itself and takes the
// proof screenshots, then exits.
static bool gAuto = false;
static int gAutoStage = 0;
static int gAutoWait = 0;
static int gSceneVerts = 0, gSceneBatches = 0, gSceneObjs[4] = { 0, 0, 0, 0 };

static float gProjMat[16];

// ---------------------------------------------------------------------------
// Coordinates.
// ---------------------------------------------------------------------------

static int gRefSx = 0, gRefSy = 0; // screen position of square tile 0 this frame

static void groundFromScreen(float px, float py, float* x, float* z)
{
    float dx = px - gRefSx;
    float dy = py - gRefSy;
    // Inverse of [col row] -> [48 32; -12 24], times 2 units per square.
    *x = 2.0f * (24.0f * dx - 32.0f * dy) / 1536.0f;
    *z = 2.0f * (12.0f * dx + 48.0f * dy) / 1536.0f;
}

static void hexGround(int tile, float offX, float offY, float* x, float* z)
{
    int sx, sy;
    tileToScreenXY(tile, &sx, &sy);
    groundFromScreen(sx + 16 + offX, sy + 8 + offY, x, z);
}

// ---------------------------------------------------------------------------
// Textures (palette index -> RGBA, cached by FID / frame / rotation).
// ---------------------------------------------------------------------------

static GLuint uploadRgba(const unsigned char* rgba, int w, int h)
{
    GLuint id = 0;
    v3_glGenTextures(1, &id);
    v3_glBindTexture(GL_TEXTURE_2D, id);
    v3_glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    v3_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    v3_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    v3_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    v3_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    v3_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return id;
}

static const Tex* textureFor(uint64_t key, const FrmId& frmId, int frame, Rotation rot)
{
    auto it = gTex.find(key);
    if (it != gTex.end()) {
        return it->second.id != 0 ? &it->second : nullptr;
    }

    Tex tex;
    CacheEntry* handle = nullptr;
    Art* art = artLock(frmId, &handle);
    if (art != nullptr) {
        int w = 0, h = 0, xo = 0, yo = 0;
        const unsigned char* data = artGetFrameData(art, frame, rot, &w, &h, &xo, &yo);
        if (data != nullptr && w > 0 && h > 0) {
            std::vector<unsigned char> rgba(static_cast<size_t>(w) * h * 4);
            for (int i = 0; i < w * h; i++) {
                unsigned char c = data[i];
                // Index 0 is transparent; the game palette holds 6 bit channels.
                // Same gamma step the 2D display palette goes through.
                rgba[i * 4 + 0] = static_cast<unsigned char>(_currentGammaTable[_cmap[c * 3 + 0] & 63] << 2);
                rgba[i * 4 + 1] = static_cast<unsigned char>(_currentGammaTable[_cmap[c * 3 + 1] & 63] << 2);
                rgba[i * 4 + 2] = static_cast<unsigned char>(_currentGammaTable[_cmap[c * 3 + 2] & 63] << 2);
                rgba[i * 4 + 3] = c == 0 ? 0 : 255;
            }
            // Some art is stippled (a transparent pixel between four opaque
            // ones, a 50% checker that the 2D view shows at 1:1). Fill those
            // holes so magnified sprites are solid.
            {
                std::vector<unsigned char> src = rgba;
                long holes = 0, opaque = 0;
                for (int y = 1; y < h - 1; y++) {
                    for (int x = 1; x < w - 1; x++) {
                        unsigned char* o = &rgba[(static_cast<size_t>(y) * w + x) * 4];
                        if (src[(static_cast<size_t>(y) * w + x) * 4 + 3] != 0) continue;
                        const unsigned char* n[4] = { &src[(static_cast<size_t>(y) * w + x - 1) * 4], &src[(static_cast<size_t>(y) * w + x + 1) * 4],
                            &src[(static_cast<size_t>(y - 1) * w + x) * 4], &src[(static_cast<size_t>(y + 1) * w + x) * 4] };
                        if (n[0][3] && n[1][3] && n[2][3] && n[3][3]) {
                            for (int c = 0; c < 3; c++) o[c] = static_cast<unsigned char>((n[0][c] + n[1][c] + n[2][c] + n[3][c]) / 4);
                            o[3] = 255;
                            holes++;
                        }
                    }
                }
                for (int i = 0; i < w * h; i++) opaque += src[i * 4 + 3] != 0;
                // A half-stippled sprite is a shadow/haze overlay: draw it
                // translucent instead of solid.
                if (holes * 5 > opaque && opaque > 0) {
                    for (int i = 0; i < w * h; i++) {
                        if (rgba[i * 4 + 3] != 0) rgba[i * 4 + 3] = 120;
                    }
                    tex.translucent = true;
                }
            }
            tex.alpha.resize(static_cast<size_t>(w) * h);
            for (int i = 0; i < w * h; i++) tex.alpha[i] = rgba[i * 4 + 3];
            tex.id = uploadRgba(rgba.data(), w, h);
            if (tex.translucent) gTranslucent.insert(tex.id);
            {
                long r = 0, g = 0, b = 0, n = 0;
                for (int i = 0; i < w * h; i++) {
                    if (rgba[i * 4 + 3] == 0) continue;
                    r += rgba[i * 4];
                    g += rgba[i * 4 + 1];
                    b += rgba[i * 4 + 2];
                    n++;
                }
                if (n == 0) n = 1;
                unsigned char avg[4] = { static_cast<unsigned char>(r / n), static_cast<unsigned char>(g / n), static_cast<unsigned char>(b / n), 255 };
                tex.avgId = uploadRgba(avg, 1, 1);
                if (gAuto && getenv("F2_VIEW3D_DBG")) {
                    long chk = 0;
                    for (int y = 1; y < h - 1; y++)
                        for (int x = 1; x < w - 1; x++)
                            if (data[y * w + x] == 0 && data[y * w + x - 1] && data[y * w + x + 1] && data[(y - 1) * w + x] && data[(y + 1) * w + x]) chk++;
                    if (chk > 50) fprintf(stderr, "VIEW3D: CHECKER art type %d fid %x %dx%d chk %ld\n", frmId.objectType(), frmId.fid(), w, h, chk);
                }
                if (gAuto && getenv("F2_VIEW3D_DBG")) fprintf(stderr, "VIEW3D: avg %d,%d,%d type %d fid %x %dx%d n %ld\n", avg[0], avg[1], avg[2], frmId.objectType(), frmId.fid(), w, h, n);
            }
            tex.w = w;
            tex.h = h;
            tex.xOff = art->xOffsets[rot];
            tex.yOff = art->yOffsets[rot];
        }
        artUnlock(handle);
    }

    auto res = gTex.emplace(key, tex);
    return tex.id != 0 ? &res.first->second : nullptr;
}

static uint64_t frmKey(const FrmId& f, int frame, int rot)
{
    uint64_t base;
    if (f.hasFid()) {
        base = static_cast<uint32_t>(f.fid());
    } else {
        base = std::hash<std::string>()(f.filePath()) & 0xFFFFFFFFu;
    }
    return base | (static_cast<uint64_t>(frame & 0xFF) << 32) | (static_cast<uint64_t>(rot & 7) << 40) | (1ull << 62);
}

// ---------------------------------------------------------------------------
// Scene building.
// ---------------------------------------------------------------------------

typedef std::unordered_map<GLuint, std::vector<Vertex>> Batches;

static void pushQuad(std::vector<Vertex>& out, const float p[4][3], float shade)
{
    // p: top-left, top-right, bottom-right, bottom-left; uv (0,0)..(1,1).
    static const float uv[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
    static const int idx[6] = { 0, 1, 2, 0, 2, 3 };
    for (int i = 0; i < 6; i++) {
        int k = idx[i];
        out.push_back({ p[k][0], p[k][1], p[k][2], uv[k][0], uv[k][1], shade });
    }
}

// A texture lying on the ground (or a roof at `lift` units), placed so its
// screen rectangle (x, y, w, h) matches where the 2D renderer draws it.
static void pushScreenRectOnGround(std::vector<Vertex>& out, float sx, float sy, int w, int h, float lift, bool twoSided = false)
{
    float p[4][3];
    const float cx[4] = { sx, sx + w, sx + w, sx };
    const float cy[4] = { sy, sy, sy + h, sy + h };
    for (int i = 0; i < 4; i++) {
        float x, z;
        groundFromScreen(cx[i], cy[i], &x, &z);
        p[i][0] = x;
        p[i][1] = lift;
        p[i][2] = z;
    }
    pushQuad(out, p, 1.0f);
    if (twoSided) {
        // Same quad with the opposite winding (roofs are seen from below).
        float q[4][3];
        memcpy(q[0], p[1], sizeof(q[0]));
        memcpy(q[1], p[0], sizeof(q[0]));
        memcpy(q[2], p[3], sizeof(q[0]));
        memcpy(q[3], p[2], sizeof(q[0]));
        static const float uv[4][2] = { { 1, 0 }, { 0, 0 }, { 0, 1 }, { 1, 1 } };
        static const int idx[6] = { 0, 1, 2, 0, 2, 3 };
        for (int i = 0; i < 6; i++) {
            int k = idx[i];
            out.push_back({ q[k][0], q[k][1], q[k][2], uv[k][0], uv[k][1], 1.0f });
        }
    }
}

// Oriented wall slab: centre (cx,cz), axis angle `a`, half length hl, half
// thickness ht. Each long side and end shows the whole sprite; the cap is the
// sprite's average colour. No faces overlap those of the neighbouring slabs
// (overlapping coplanar faces z-fought into a checkerboard).
static void pushSlab(Batches& batches, const Tex& t, float cx, float cz, float a, float hl, float ht, float height)
{
    std::vector<Vertex>& out = batches[t.id];
    const float dx = cosf(a), dz = sinf(a);
    const float nx = -dz, nz = dx;
    // Face with outward normal m, centre c, half width hw; viewer's right is (mz,-mx).
    auto face = [&](float mx, float mz, float fcx, float fcz, float hw, float shade) {
        float rx = mz, rz = -mx;
        float p[4][3] = {
            { fcx - rx * hw, height, fcz - rz * hw },
            { fcx + rx * hw, height, fcz + rz * hw },
            { fcx + rx * hw, 0, fcz + rz * hw },
            { fcx - rx * hw, 0, fcz - rz * hw },
        };
        pushQuad(out, p, shade);
    };
    face(nx, nz, cx + nx * ht, cz + nz * ht, hl, 0.95f);
    face(-nx, -nz, cx - nx * ht, cz - nz * ht, hl, 0.75f);
    face(dx, dz, cx + dx * hl, cz + dz * hl, ht, 0.85f);
    face(-dx, -dz, cx - dx * hl, cz - dz * hl, ht, 0.65f);
    // Cap, wound clockwise seen from above.
    float c[4][2] = {
        { cx - dx * hl - nx * ht, cz - dz * hl - nz * ht },
        { cx + dx * hl - nx * ht, cz + dz * hl - nz * ht },
        { cx + dx * hl + nx * ht, cz + dz * hl + nz * ht },
        { cx - dx * hl + nx * ht, cz - dz * hl + nz * ht },
    };
    float cr = (c[1][0] - c[0][0]) * (c[2][1] - c[0][1]) - (c[1][1] - c[0][1]) * (c[2][0] - c[0][0]);
    if (cr < 0) {
        std::swap(c[1], c[3]);
    }
    float p[4][3];
    for (int i = 0; i < 4; i++) {
        p[i][0] = c[i][0];
        p[i][1] = height;
        p[i][2] = c[i][1];
    }
    pushQuad(batches[t.avgId], p, 0.8f);
}

static float wrapPi(float a)
{
    while (a > M_PI) a -= 2 * M_PI;
    while (a < -M_PI) a += 2 * M_PI;
    return a;
}

static float gRotAngle[ROTATION_COUNT];
static float gOrigCamAngle; // direction from a critter to the original 2D camera

static void computeRotationAngles()
{
    const int base = 20100;
    float bx, bz;
    hexGround(base, 0, 0, &bx, &bz);
    for (int r = 0; r < ROTATION_COUNT; r++) {
        int t = tileGetTileInDirection(base, static_cast<Rotation>(r), 1);
        float x, z;
        hexGround(t, 0, 0, &x, &z);
        gRotAngle[r] = atan2f(z - bz, x - bx);
    }
    // Screen-down on the ground is toward the original camera.
    float dx, dz;
    groundFromScreen(gRefSx, gRefSy + 100, &dx, &dz);
    float ox, oz;
    groundFromScreen(gRefSx, gRefSy, &ox, &oz);
    gOrigCamAngle = atan2f(dz - oz, dx - ox);
}

// ---------------------------------------------------------------------------
// Picking records (filled while the scene is built) and control-mode state.
// ---------------------------------------------------------------------------

struct Pick {
    Object* obj = nullptr;
    bool slab = false;
    float p[4][3]; // billboard corners: top-left, top-right, bottom-right, bottom-left
    const Tex* tex = nullptr;
    float cx = 0, cz = 0, a = 0, hl = 0, ht = 0, height = 0; // slab
};
static std::vector<Pick> gPicks;
static Object* gPickObj = nullptr; // set around pushBillboard calls
static Object* gHoverObj = nullptr;
static int gHoverTile = -1;
static char gHoverName[160];
static std::string gFloatText; // latest floating line (NPC barks), shown at the bottom
static Uint32 gFloatUntil = 0;
static bool gControl = false;   // control mode (Tab)
static bool gCaptured = false;  // mouse captured (relative mode)
static bool gUseReq = false, gLookReq = false, gClickReq = false;
static bool gCombatBanner = false;
static bool gMenuPause = false;
static int gMoveCount = 0;       // steps issued (autotest log)
static bool gPlay = false;       // scripted play test (F2_VIEW3D_PLAY)

// Engine-font text as a texture (cached by string).
struct TextTex {
    GLuint id = 0;
    int w = 0, h = 0;
};
static std::unordered_map<std::string, TextTex> gTextTex;

static float gBias = 0; // per-object push toward the camera (see buildScene)

static void pushBillboard(Batches& batches, const Tex& t, float gx, float gz, float lift, float xShiftPx)
{
    float nx = gCam.x - gx, nz = gCam.z - gz;
    float len = sqrtf(nx * nx + nz * nz);
    if (len < 1e-4f) return;
    nx /= len;
    nz /= len;
    // Objects sharing a hex (or overlapping in 2D) have the same depth; the 2D
    // renderer orders them by list position, so later ones are nudged forward.
    gx += nx * gBias;
    gz += nz * gBias;
    float rx = nz, rz = -nx; // camera right, seen from the camera
    float hw = t.w / kPx * 0.5f;
    float hh = t.h / kPx;
    float sx = xShiftPx / kPx;
    float cx = gx + rx * sx, cz = gz + rz * sx;
    float p[4][3] = {
        { cx - rx * hw, lift + hh, cz - rz * hw },
        { cx + rx * hw, lift + hh, cz + rz * hw },
        { cx + rx * hw, lift, cz + rz * hw },
        { cx - rx * hw, lift, cz - rz * hw },
    };
    pushQuad(batches[t.id], p, 1.0f);
    if (gPickObj != nullptr && !t.translucent) {
        Pick pk;
        pk.obj = gPickObj;
        memcpy(pk.p, p, sizeof(p));
        pk.tex = &t;
        gPicks.push_back(pk);
    }
}

#define TRACE(s) do { if (gAuto) { fprintf(stderr, "VIEW3D: trace %s\n", s); fflush(stderr);} } while (0)
static int gHide = -1;
static void buildScene(Batches& batches)
{
    if (gHide < 0) { const char* h = getenv("F2_VIEW3D_HIDE"); gHide = h ? atoi(h) : 0; }
    TRACE("build start");
    gPicks.clear();
    int elevation = gDude != nullptr ? gDude->elevation : 0;

    // Reference point for the ground mapping, from the engine's own helper.
    squareTileToScreenXY(0, &gRefSx, &gRefSy, elevation);
    computeRotationAngles();

    // Floors (and optional roofs): one textured quad per square tile.
    int gw = tileView3dSquareGridWidth();
    int gh = tileView3dSquareGridHeight();
    for (int sq = 0; sq < gw * gh; sq++) {
        int frame = tileView3dGetFloorFrame(elevation, sq);
        if (frame >= 0 && !(gHide & 4)) {
            TileFrmId frm(static_cast<TileFrameId>(frame));
            const Tex* t = textureFor(frmKey(frm, 0, 0) ^ 0x1000000000000ull, frm, 0, ROTATION_NE);
            if (t != nullptr) {
                int sx, sy;
                squareTileToScreenXY(sq, &sx, &sy, elevation);
                pushScreenRectOnGround(batches[t->id], sx, sy, t->w, t->h, 0.0f);
            }
        }
        if (gRoofs) {
            int rframe = tileView3dGetRoofFrame(elevation, sq);
            if (rframe >= 0) {
                TileFrmId frm(static_cast<TileFrameId>(rframe));
                const Tex* t = textureFor(frmKey(frm, 0, 0) ^ 0x2000000000000ull, frm, 0, ROTATION_NE);
                if (t != nullptr) {
                    int sx, sy;
                    squareTileToRoofScreenXY(sq, &sx, &sy, elevation);
                    pushScreenRectOnGround(batches[t->id], sx, sy + kRoofShiftPx, t->w, t->h, kRoofShiftPx / kPx, true);
                }
            }
        }
    }

    TRACE("floors done");

    // Wall hexes of this elevation, to orient each slab along its neighbours.
    std::unordered_set<int> wallTiles;
    for (Object* obj = objectFindFirstAtElevation(elevation); obj != nullptr; obj = objectFindNextAtElevation()) {
        if ((obj->flags & OBJECT_HIDDEN) == 0 && obj->tile != -1 && FrmId(obj).objectType() == OBJ_TYPE_WALL) {
            FrmId f(obj);
            const Tex* t = textureFor(frmKey(f, obj->frame, 0), f, obj->frame, ROTATION_NE);
            if (t != nullptr && t->w >= 4 && t->h >= 4) wallTiles.insert(obj->tile); // 1x1 art = invisible blocker
        }
    }

    // Enclosure: from the dude, walk 6 hex directions up to 40 hexes; a direction is
    // blocked by the first visible wall slab (or one touching it). Used by the
    // interior signal (a vault or cave room is walled in on (nearly) all sides).
    gBlockedDirs = 0;
    if (gDude != nullptr && gDude->tile != -1) {
        for (int r = 0; r < 6; r++) {
            for (int step = 1; step <= 40; step++) {
                int t = tileGetTileInDirection(gDude->tile, static_cast<Rotation>(r), step);
                if (t == -1) break;
                int t2 = tileGetTileInDirection(t, static_cast<Rotation>((r + 1) % 6), 1);
                if (wallTiles.count(t) != 0 || (t2 != -1 && wallTiles.count(t2) != 0)) {
                    gBlockedDirs++;
                    break;
                }
            }
        }
    }

    // Objects.
    std::unordered_map<int, int> perTile;
    for (Object* obj = objectFindFirstAtElevation(elevation); obj != nullptr; obj = objectFindNextAtElevation()) {
        if ((obj->flags & OBJECT_HIDDEN) != 0 || obj->tile == -1) continue;
        FrmId frm(obj);
        ObjectType type = frm.objectType();
        if (type == OBJ_TYPE_MISC || type == OBJ_TYPE_INTERFACE || type == OBJ_TYPE_TILE || type == OBJ_TYPE_INVALID) continue;
        if (artIsObjectTypeHidden(type) != 0) continue;

        float gx, gz;
        hexGround(obj->tile, static_cast<float>(obj->x), static_cast<float>(obj->y), &gx, &gz);
        gBias = 0.03f * static_cast<float>(perTile[obj->tile]++);

        if (type == OBJ_TYPE_WALL) {
            if (gHide & 1) continue;
            const Tex* t = textureFor(frmKey(frm, obj->frame, 0), frm, obj->frame, ROTATION_NE);
            if (t != nullptr && t->w >= 4 && t->h >= 4) {
                // Axis: toward a wall neighbour (prefer an opposite pair); a lone
                // wall is a small pillar.
                float angle = gRotAngle[0];
                float hl = 0.45f, ht = 0.45f;
                int found = -1;
                for (int r = 0; r < 3 && found < 0; r++) {
                    int a = tileGetTileInDirection(obj->tile, static_cast<Rotation>(r), 1);
                    int b = tileGetTileInDirection(obj->tile, static_cast<Rotation>(r + 3), 1);
                    if (wallTiles.count(a) && wallTiles.count(b)) found = r;
                }
                for (int r = 0; r < 6 && found < 0; r++) {
                    if (wallTiles.count(tileGetTileInDirection(obj->tile, static_cast<Rotation>(r), 1))) found = r;
                }
                if (found >= 0) {
                    angle = gRotAngle[found];
                    hl = 0.5f;
                    ht = 0.2f;
                }
                pushSlab(batches, *t, gx, gz, angle, hl, ht, kWallHeight);
                {
                    Pick pk;
                    pk.obj = obj;
                    pk.slab = true;
                    pk.cx = gx; pk.cz = gz; pk.a = angle; pk.hl = hl; pk.ht = ht; pk.height = kWallHeight;
                    gPicks.push_back(pk);
                }
                gSceneObjs[0]++;
            }
            continue;
        }

        if (type != OBJ_TYPE_WALL && (gHide & 2)) continue;
        if ((obj->flags & OBJECT_FLAT) != 0) {
            // Decals, blood, rugs: lie on the ground, screen rect as in 2D.
            const Tex* t = textureFor(frmKey(frm, obj->frame, obj->rotation), frm, obj->frame, obj->rotation);
            if (t != nullptr) {
                int sx, sy;
                tileToScreenXY(obj->tile, &sx, &sy);
                float ax = sx + 16 + obj->x + t->xOff - t->w / 2;
                float ay = sy + 8 + obj->y + t->yOff - (t->h - 1);
                pushScreenRectOnGround(batches[t->id], ax, ay, t->w, t->h, 0.02f);
            }
            if (type == OBJ_TYPE_ITEM) {
                // Ground items are drawn flat but must stay pickable: a small
                // camera-facing pick-only quad (no alpha test) above the hex.
                float nx = gCam.x - gx, nz = gCam.z - gz, l = sqrtf(nx * nx + nz * nz);
                if (l > 1e-4f) {
                    float rx = nz / l, rz = -nx / l, hw = 0.4f, lift = 0.0f, hh = 0.5f;
                    Pick pk;
                    pk.obj = obj;
                    pk.slab = false;
                    pk.tex = nullptr;
                    float q[4][3] = { { gx - rx * hw, lift + hh, gz - rz * hw }, { gx + rx * hw, lift + hh, gz + rz * hw }, { gx + rx * hw, lift, gz + rz * hw }, { gx - rx * hw, lift, gz - rz * hw } };
                    memcpy(pk.p, q, sizeof(q));
                    gPicks.push_back(pk);
                }
            }
            continue;
        }

        if (obj == gDude && !gFree) continue; // first person: don't draw ourselves

        if (type == OBJ_TYPE_CRITTER) {
            // Pick the one of the 6 rotation arts that matches the camera angle.
            float toCam = atan2f(gCam.z - gz, gCam.x - gx);
            float want = gRotAngle[obj->rotation] + gOrigCamAngle - toCam;
            int best = obj->rotation;
            float bestD = 1e9f;
            for (int r = 0; r < ROTATION_COUNT; r++) {
                float d = fabsf(wrapPi(gRotAngle[r] - want));
                if (d < bestD) {
                    bestD = d;
                    best = r;
                }
            }
            AnimationType anim = frm.animationType();
            FrmId rfrm(obj, anim, static_cast<Rotation>(best));
            const Tex* t = textureFor(frmKey(rfrm, obj->frame, best), rfrm, obj->frame, static_cast<Rotation>(best));
            if (t == nullptr) {
                t = textureFor(frmKey(frm, obj->frame, obj->rotation), frm, obj->frame, obj->rotation);
            }
            if (t != nullptr) {
                gPickObj = obj;
                pushBillboard(batches, *t, gx, gz, -t->yOff / kPx, static_cast<float>(t->xOff));
                gPickObj = nullptr;
                gSceneObjs[1]++;
            }
            continue;
        }

        const Tex* t = textureFor(frmKey(frm, obj->frame, obj->rotation), frm, obj->frame, obj->rotation);
        if (t != nullptr) {
            gPickObj = obj;
            pushBillboard(batches, *t, gx, gz, -t->yOff / kPx, static_cast<float>(t->xOff));
            gPickObj = nullptr;
            gSceneObjs[type == OBJ_TYPE_ITEM ? 2 : 3]++;
        }
    }
}

// ---------------------------------------------------------------------------
// Matrices.
// ---------------------------------------------------------------------------

static void matMul(const float* a, const float* b, float* out)
{
    float r[16];
    for (int c = 0; c < 4; c++)
        for (int rr = 0; rr < 4; rr++) {
            float s = 0;
            for (int k = 0; k < 4; k++) s += a[k * 4 + rr] * b[c * 4 + k];
            r[c * 4 + rr] = s;
        }
    memcpy(out, r, sizeof(r));
}

static void buildMvp(float* mvp)
{
    float cp = cosf(gCam.pitch);
    float fx = cp * cosf(gCam.yaw), fy = sinf(gCam.pitch), fz = cp * sinf(gCam.yaw);
    // Right = f x up.
    float rx = -fz, ry = 0, rz = fx;
    float rl = sqrtf(rx * rx + rz * rz);
    rx /= rl;
    rz /= rl;
    // Up = r x f.
    float ux = ry * fz - rz * fy, uy = rz * fx - rx * fz, uz = rx * fy - ry * fx;
    gFwdV[0] = fx; gFwdV[1] = fy; gFwdV[2] = fz;
    gRightV[0] = rx; gRightV[1] = ry; gRightV[2] = rz;
    gUpV[0] = ux; gUpV[1] = uy; gUpV[2] = uz;
    float view[16] = {
        rx, ux, -fx, 0,
        ry, uy, -fy, 0,
        rz, uz, -fz, 0,
        -(rx * gCam.x + ry * gCam.y + rz * gCam.z),
        -(ux * gCam.x + uy * gCam.y + uz * gCam.z),
        (fx * gCam.x + fy * gCam.y + fz * gCam.z),
        1
    };
    float fovy = 70.0f * static_cast<float>(M_PI) / 180.0f;
    float aspect = static_cast<float>(gW) / static_cast<float>(gH);
    float n = 0.1f, f = 500.0f;
    float t = 1.0f / tanf(fovy / 2);
    float proj[16] = {
        t / aspect, 0, 0, 0,
        0, t, 0, 0,
        0, 0, (f + n) / (n - f), -1,
        0, 0, 2 * f * n / (n - f), 0
    };
    matMul(proj, view, mvp);
}

// ---------------------------------------------------------------------------
// Window and GL setup.
// ---------------------------------------------------------------------------

static const char* kVs = "#version 330 core\n"
                         "layout(location=0) in vec3 p; layout(location=1) in vec2 uv; layout(location=2) in float sh;\n"
                         "uniform mat4 mvp; out vec2 vuv; out float vsh; out vec3 vpos;\n"
                         "void main(){ vuv=uv; vsh=sh; vpos=p; gl_Position=mvp*vec4(p,1.0); }\n";
static const char* kFs = "#version 330 core\n"
                         "in vec2 vuv; in float vsh; in vec3 vpos; uniform sampler2D tex; out vec4 col;\n"
                         "uniform vec3 uCam; uniform vec3 uFogCol; uniform float uFogDens; uniform vec3 uTint;\n"
                         "void main(){ vec4 c=texture(tex,vuv); if(c.a<0.02) discard;\n"
                         "  vec3 rgb=c.rgb*vsh*uTint;\n"
                         "  float f=min(1.0-exp(-length(vpos-uCam)*uFogDens),0.94);\n"
                         "  col=vec4(mix(rgb,uFogCol,f),c.a); }\n";

// Procedural sky: a fullscreen triangle, ray direction rebuilt from the camera basis.
static const char* kSkyVs = "#version 330 core\n"
                            "out vec2 ndc;\n"
                            "void main(){ vec2 q=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));\n"
                            "  ndc=q*2.0-1.0; gl_Position=vec4(ndc,0.0,1.0); }\n";
static const char* kSkyFs = "#version 330 core\n"
                            "in vec2 ndc; out vec4 col;\n"
                            "uniform vec3 uRight,uUp,uFwd; uniform float uTanY,uAspect;\n"
                            "uniform vec3 uZen,uHor,uSunDir,uMoonDir; uniform float uDay,uNight,uInterior;\n"
                            "float hash(vec3 q){ return fract(sin(dot(q,vec3(12.9898,78.233,37.719)))*43758.5453); }\n"
                            "void main(){\n"
                            "  vec3 r=normalize(uFwd+ndc.x*uTanY*uAspect*uRight+ndc.y*uTanY*uUp);\n"
                            "  if(uInterior>0.5){ col=vec4(uHor,1.0); return; }\n"
                            "  float h=r.y;\n"
                            "  float t=pow(clamp(h,0.0,1.0),0.55);\n"
                            "  vec3 sky=mix(uHor,uZen,t);\n"
                            "  float up=smoothstep(-0.02,0.03,h);\n"
                            "  float sd=max(dot(r,uSunDir),0.0);\n"
                            "  float sunUp=clamp(uSunDir.y*4.0+0.6,0.0,1.0);\n"
                            "  sky+=vec3(1.0,0.62,0.30)*pow(sd,6.0)*0.30*sunUp;\n"
                            "  sky+=vec3(1.0,0.85,0.60)*pow(sd,64.0)*0.5*sunUp;\n"
                            "  sky=mix(sky,vec3(1.0,0.96,0.82)*2.0,smoothstep(0.99935,0.99965,sd)*sunUp*up);\n"
                            "  float md=max(dot(r,uMoonDir),0.0);\n"
                            "  sky+=vec3(0.30,0.35,0.50)*pow(md,40.0)*0.35*uNight*up;\n"
                            "  sky=mix(sky,vec3(0.90,0.92,0.98),smoothstep(0.9991,0.9994,md)*uNight*up);\n"
                            "  vec3 g=floor(r*170.0); float hs=hash(g);\n"
                            "  float star=step(0.9965,hs)*(0.4+0.6*hash(g+7.0))*uNight*up*smoothstep(0.0,0.12,h);\n"
                            "  sky+=vec3(star);\n"
                            "  col=vec4(sky,1.0);\n"
                            "}\n";

static GLuint compile(GLenum type, const char* src)
{
    GLuint s = v3_glCreateShader(type);
    v3_glShaderSource(s, 1, &src, nullptr);
    v3_glCompileShader(s);
    GLint ok = 0;
    v3_glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        v3_glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        debugPrint("VIEW3D: shader error: %s\n", log);
    }
    return s;
}

static bool openWindow()
{
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    SDL_Window* prevWin = SDL_GL_GetCurrentWindow();
    SDL_GLContext prevCtx = SDL_GL_GetCurrentContext();

    if (const char* sz = getenv("F2_VIEW3D_SIZE")) sscanf(sz, "%dx%d", &gW, &gH);
    gWin = SDL_CreateWindow("Fallout 2 Dualscreen - 3D view (spike)", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, gW, gH,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_SHOWN);
    if (gWin != nullptr) {
        int px, py;
        if (const char* ps = getenv("F2_VIEW3D_POS")) {
            if (sscanf(ps, "%d,%d", &px, &py) == 2) SDL_SetWindowPosition(gWin, px, py);
        }
    }
    if (gWin == nullptr) {
        debugPrint("VIEW3D: window failed: %s\n", SDL_GetError());
        return false;
    }
    gWinId = SDL_GetWindowID(gWin);
    gCtx = SDL_GL_CreateContext(gWin);
    if (gCtx == nullptr) {
        debugPrint("VIEW3D: GL context failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(gWin);
        gWin = nullptr;
        if (prevCtx != nullptr) SDL_GL_MakeCurrent(prevWin, prevCtx);
        return false;
    }
    SDL_GL_MakeCurrent(gWin, gCtx);
    SDL_GL_SetSwapInterval(0);

    if (!v3LoadGl()) {
        SDL_GL_DeleteContext(gCtx);
        SDL_DestroyWindow(gWin);
        gCtx = nullptr;
        gWin = nullptr;
        if (prevCtx != nullptr) SDL_GL_MakeCurrent(prevWin, prevCtx);
        return false;
    }
    debugPrint("VIEW3D: GL %s on %s\n", v3_glGetString(GL_VERSION), v3_glGetString(GL_RENDERER));

    GLuint vs = compile(GL_VERTEX_SHADER, kVs), fs = compile(GL_FRAGMENT_SHADER, kFs);
    gProg = v3_glCreateProgram();
    v3_glAttachShader(gProg, vs);
    v3_glAttachShader(gProg, fs);
    v3_glLinkProgram(gProg);
    GLint ok = 0;
    v3_glGetProgramiv(gProg, GL_LINK_STATUS, &ok);
    if (!ok) debugPrint("VIEW3D: program link failed\n");
    gUMvp = v3_glGetUniformLocation(gProg, "mvp");

    GLuint svs = compile(GL_VERTEX_SHADER, kSkyVs), sfs = compile(GL_FRAGMENT_SHADER, kSkyFs);
    gSkyProg = v3_glCreateProgram();
    v3_glAttachShader(gSkyProg, svs);
    v3_glAttachShader(gSkyProg, sfs);
    v3_glLinkProgram(gSkyProg);
    v3_glGetProgramiv(gSkyProg, GL_LINK_STATUS, &ok);
    if (!ok) debugPrint("VIEW3D: sky program link failed\n");
    v3_glGenVertexArrays(1, &gSkyVao); // attribute-less: the vertex shader uses gl_VertexID

    v3_glGenVertexArrays(1, &gVao);
    v3_glBindVertexArray(gVao);
    v3_glGenBuffers(1, &gVbo);
    v3_glBindBuffer(GL_ARRAY_BUFFER, gVbo);
    v3_glVertexAttribPointer(0, 3, GL_FLOAT, 0, sizeof(Vertex), (void*)0);
    v3_glEnableVertexAttribArray(0);
    v3_glVertexAttribPointer(1, 2, GL_FLOAT, 0, sizeof(Vertex), (void*)(3 * sizeof(float)));
    v3_glEnableVertexAttribArray(1);
    v3_glVertexAttribPointer(2, 1, GL_FLOAT, 0, sizeof(Vertex), (void*)(5 * sizeof(float)));
    v3_glEnableVertexAttribArray(2);

    unsigned char white[4] = { 200, 200, 200, 255 };
    gWhiteTex = uploadRgba(white, 1, 1);

    gTex.clear(); // textures belong to the context that was just created

    if (prevCtx != nullptr) SDL_GL_MakeCurrent(prevWin, prevCtx);

    // Start at the player, looking along the player's facing.
    gFree = false;
    gCam.yaw = 0;
    gCam.pitch = 0;
    gLastTicks = SDL_GetPerformanceCounter();
    memset(gKeys, 0, sizeof(gKeys));
    debugPrint("VIEW3D: opened (F11 closes, F toggles free-fly, WASD/QE move, hold RMB to look, P screenshot, R roofs)\n");
    return true;
}

static void closeWindow()
{
    if (gWin == nullptr) return;
    SDL_Window* prevWin = SDL_GL_GetCurrentWindow();
    SDL_GLContext prevCtx = SDL_GL_GetCurrentContext();
    SDL_GL_MakeCurrent(gWin, gCtx);
    for (auto& kv : gTex) {
        if (kv.second.id != 0) v3_glDeleteTextures(1, &kv.second.id);
    }
    gTex.clear();
    gTextTex.clear();
    if (gCaptured && !gAuto) SDL_SetRelativeMouseMode(SDL_FALSE);
    gCaptured = false;
    gControl = false;
    SDL_GL_DeleteContext(gCtx);
    SDL_DestroyWindow(gWin);
    gWin = nullptr;
    gCtx = nullptr;
    gWinId = 0;
    if (prevCtx != nullptr && prevWin != gWin) SDL_GL_MakeCurrent(prevWin, prevCtx);
}

static void toggleWindow()
{
    if (gWin != nullptr) {
        closeWindow();
    } else {
        openWindow();
    }
}

// ---------------------------------------------------------------------------
// Screenshot (glReadPixels -> PNG).
// ---------------------------------------------------------------------------

static void saveShot(const char* name)
{
    std::vector<unsigned char> px(static_cast<size_t>(gW) * gH * 4), flipped(px.size());
    v3_glPixelStorei(GL_PACK_ALIGNMENT, 1);
    v3_glReadPixels(0, 0, gW, gH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    for (int y = 0; y < gH; y++) {
        memcpy(&flipped[static_cast<size_t>(y) * gW * 4], &px[static_cast<size_t>(gH - 1 - y) * gW * 4], static_cast<size_t>(gW) * 4);
        for (int x = 0; x < gW; x++) flipped[(static_cast<size_t>(y) * gW + x) * 4 + 3] = 255;
    }
    char path[1024];
    if (name != nullptr) {
        snprintf(path, sizeof(path), "%s/view3d_%s.png", gShotDir.c_str(), name);
    } else {
        snprintf(path, sizeof(path), "%s/view3d_%03d.png", gShotDir.c_str(), gShotIndex++);
    }
    unsigned err = lodepng_encode32_file(path, flipped.data(), gW, gH);
    debugPrint("VIEW3D: screenshot %s (%s)\n", path, err ? "FAILED" : "ok");
    fprintf(stderr, "VIEW3D: screenshot %s (%s)\n", path, err ? "FAILED" : "ok");
}

// ---------------------------------------------------------------------------
// Camera update and frame.
// ---------------------------------------------------------------------------

static void updateCamera(float dt)
{
    if (gDude == nullptr || gDude->tile == -1) return;

    // The reference point must be fresh for any hex -> world conversion.
    int elevation = gDude->elevation;
    squareTileToScreenXY(0, &gRefSx, &gRefSy, elevation);

    if (!gFree) {
        float x, z;
        hexGround(gDude->tile, static_cast<float>(gDude->x), static_cast<float>(gDude->y), &x, &z);
        gCam.x = x;
        gCam.z = z;
        gCam.y = kEyeHeight;
        return;
    }

    float speed = (gKeys[SDL_SCANCODE_LSHIFT] ? 36.0f : 12.0f) * dt;
    float cp = cosf(gCam.pitch);
    float fx = cp * cosf(gCam.yaw), fy = sinf(gCam.pitch), fz = cp * sinf(gCam.yaw);
    float rx = -sinf(gCam.yaw), rz = cosf(gCam.yaw);
    float mx = 0, my = 0, mz = 0;
    if (gKeys[SDL_SCANCODE_W]) { mx += fx; my += fy; mz += fz; }
    if (gKeys[SDL_SCANCODE_S]) { mx -= fx; my -= fy; mz -= fz; }
    if (gKeys[SDL_SCANCODE_D]) { mx += rx; mz += rz; }
    if (gKeys[SDL_SCANCODE_A]) { mx -= rx; mz -= rz; }
    if (gKeys[SDL_SCANCODE_E] || gKeys[SDL_SCANCODE_SPACE]) my += 1;
    if (gKeys[SDL_SCANCODE_Q] || gKeys[SDL_SCANCODE_LCTRL]) my -= 1;
    gCam.x += mx * speed;
    gCam.y += my * speed;
    gCam.z += mz * speed;
}

static void autoFacing()
{
    // Face the way the player faces.
    if (gDude != nullptr) {
        gCam.yaw = gRotAngle[gDude->rotation];
    }
}

static Object* nearestCritter(float* ox, float* oz)
{
    Object* best = nullptr;
    float bd = 1e9f;
    int elevation = gDude->elevation;
    float dx0, dz0;
    hexGround(gDude->tile, 0, 0, &dx0, &dz0);
    for (Object* o = objectFindFirstAtElevation(elevation); o != nullptr; o = objectFindNextAtElevation()) {
        if (o == gDude || o->tile == -1 || (o->flags & OBJECT_HIDDEN) != 0) continue;
        if (FrmId(o).objectType() != OBJ_TYPE_CRITTER) continue;
        float x, z;
        hexGround(o->tile, 0, 0, &x, &z);
        float d = (x - dx0) * (x - dx0) + (z - dz0) * (z - dz0);
        if (d < bd) {
            bd = d;
            best = o;
            *ox = x;
            *oz = z;
        }
    }
    return best;
}

// Returns true when the auto script wants to exit.

// Scripted play test (F2_VIEW3D_PLAY=1 with F2_VIEW3D_AUTO): drives control mode
// through gKeys / request flags only; every action is issued by controlTick through
// the engine's player commands, like real input would.
static Object* nearestOfType(ObjectType want, bool aliveOnly, bool noContainer = false)
{
    Object* best = nullptr;
    float bd = 1e9f;
    float dx0, dz0;
    hexGround(gDude->tile, 0, 0, &dx0, &dz0);
    for (Object* o = objectFindFirstAtElevation(gDude->elevation); o != nullptr; o = objectFindNextAtElevation()) {
        if (o == gDude || o->tile == -1 || (o->flags & OBJECT_HIDDEN) != 0) continue;
        if (FrmId(o).objectType() != want) continue;
        if (aliveOnly && critterIsDead(o)) continue;
        if (want == OBJ_TYPE_CRITTER && !_obj_action_can_talk_to(o)) continue;
        if (want == OBJ_TYPE_ITEM && noContainer && itemGetType(o) == ITEM_TYPE_CONTAINER) continue;
        float x, z;
        hexGround(o->tile, 0, 0, &x, &z);
        float d = (x - dx0) * (x - dx0) + (z - dz0) * (z - dz0);
        if (d < bd) {
            bd = d;
            best = o;
        }
    }
    return best;
}

static bool aimAt(Object* o)
{
    for (const Pick& pk : gPicks) {
        if (pk.obj != o || pk.slab) continue;
        float cx = 0, cy = 0, cz = 0;
        for (int i = 0; i < 4; i++) { cx += pk.p[i][0] / 4; cy += pk.p[i][1] / 4; cz += pk.p[i][2] / 4; }
        float dx = cx - gCam.x, dy = cy - gCam.y, dz = cz - gCam.z;
        gCam.yaw = atan2f(dz, dx);
        gCam.pitch = atan2f(dy, sqrtf(dx * dx + dz * dz));
        return true;
    }
    return false;
}

static int itemCountAt(int tile, int pid)
{
    int n = 0;
    for (Object* o = objectFindFirstAtLocation(gDude->elevation, tile); o != nullptr; o = objectFindNextAtLocation()) {
        if (o->pid == pid) n++;
    }
    return n;
}

static void autoPlayStep()
{
    static int ps = 0, walkFrames = 0, waitFrames = 0, startTile = -1, itemTile = -1, itemPid = -1, itemCount0 = 0;
    static Object* item = nullptr;
    static Object* npc = nullptr;
    static Object* walkTgt = nullptr;
    static const char* tag = "";
    auto log = [&](const char* what) {
        fprintf(stderr, "PLAY: %s | dude tile %d hover '%s' moves %d\n", what, gDude->tile, gHoverName, gMoveCount);
        fflush(stderr);
    };
    const float kPi = static_cast<float>(M_PI);
    switch (ps) {
    case 0: {
        if (gDude == nullptr || gDude->tile == -1 || isoIsDisabled()) {
            gAutoWait = 5;
            break;
        }
        const char* env = getenv("F2_VIEW3D_PLAY_LOAD"); // else the game was started on the map with --dev-map
        if (env != nullptr && *env != '\0') {
            char name[64];
            snprintf(name, sizeof(name), "%s", env);
            fprintf(stderr, "PLAY: loading map %s rc=%d\n", name, mapLoadByName(name));
            tileWindowRefresh();
        }
        gAutoWait = 60;
        ps = 1;
        break;
    }
    case 1: {
        gControl = true;
        gFree = false;
        walkTgt = nearestOfType(OBJ_TYPE_ITEM, false);
        item = nearestOfType(OBJ_TYPE_ITEM, false, true);
        if (item != nullptr) walkTgt = item;
        npc = nearestOfType(OBJ_TYPE_CRITTER, true);
        float dx0, dz0, x, z;
        hexGround(gDude->tile, 0, 0, &dx0, &dz0);
        Object* look = walkTgt != nullptr ? walkTgt : npc;
        if (look != nullptr) {
            hexGround(look->tile, 0, 0, &x, &z);
            gCam.yaw = atan2f(z - dz0, x - dx0);
        }
        gCam.pitch = -0.03f;
        startTile = gDude->tile;
        fprintf(stderr, "PLAY: map %s dude tile %d item %s (tile %d, %d hexes) npc %s (tile %d, %d hexes)\n", gMapHeader.name, gDude->tile,
            item ? objectGetName(item) : "none", item ? item->tile : -1, item ? tileDistanceBetween(gDude->tile, item->tile) : -1,
            npc ? objectGetName(npc) : "none", npc ? npc->tile : -1, npc ? tileDistanceBetween(gDude->tile, npc->tile) : -1);
        if (getenv("F2_VIEW3D_PLAY_SCAN") != nullptr) exit(EXIT_SUCCESS);
        gAutoWait = 8;
        ps = 2;
        break;
    }
    case 2:
        saveShot("fp_walk_before");
        log("before walk");
        gKeys[SDL_SCANCODE_W] = true;
        walkFrames = 0;
        ps = 3;
        break;
    case 3:
        walkFrames++;
        if (walkTgt != nullptr && tileDistanceBetween(walkTgt->tile, gDude->tile) > 1) { // steer like mouse-look would: keep the target ahead
            float dx0, dz0, x, z;
            hexGround(gDude->tile, 0, 0, &dx0, &dz0);
            hexGround(walkTgt->tile, 0, 0, &x, &z);
            gCam.yaw = atan2f(z - dz0, x - dx0);
        }
        gKeys[SDL_SCANCODE_LSHIFT] = true; // run rule
        if ((walkTgt != nullptr && walkTgt == item ? tileDistanceBetween(item->tile, gDude->tile) <= 6 : tileDistanceBetween(startTile, gDude->tile) >= 5) || walkFrames > 700) {
            gKeys[SDL_SCANCODE_LSHIFT] = false;
            gKeys[SDL_SCANCODE_W] = false;
            waitFrames = 0;
            ps = 4;
        }
        break;
    case 4:
        if (animationIsBusy(gDude) && ++waitFrames < 200) break;
        saveShot("fp_walk_after");
        fprintf(stderr, "PLAY: walked %d hexes from tile %d to %d in %d frames, %d steps issued\n", tileDistanceBetween(startTile, gDude->tile), startTile, gDude->tile, walkFrames, gMoveCount);
        gCam.yaw += kPi / 2; // turn 90 degrees (mouse-look equivalent)
        gAutoWait = 6;
        ps = 5;
        break;
    case 5:
        saveShot("fp_turned_left");
        item = nearestOfType(OBJ_TYPE_ITEM, false, true);
        if (item != nullptr) {
            itemTile = item->tile;
            itemPid = item->pid;
            itemCount0 = itemCountAt(itemTile, itemPid);
            if (!aimAt(item)) fprintf(stderr, "PLAY: item has no billboard to aim at\n");
        }
        gAutoWait = 6;
        ps = 6;
        break;
    case 6:
        log("aimed at item");
        saveShot("fp_hover_item");
        if (item != nullptr && gHoverObj == item) {
            gUseReq = true; // E
            fprintf(stderr, "PLAY: E on '%s'\n", gHoverName);
        } else {
            fprintf(stderr, "PLAY: hover did not land on the item (hover obj %p)\n", (void*)gHoverObj);
        }
        waitFrames = 0;
        ps = 7;
        break;
    case 7:
        if (++waitFrames < 700 && (waitFrames < 10 || animationIsBusy(gDude))) break;
        fprintf(stderr, "PLAY: pickup %s after %d frames (items of that kind on its hex: %d -> %d)\n", itemCountAt(itemTile, itemPid) < itemCount0 ? "DONE" : "not done", waitFrames, itemCount0, itemCountAt(itemTile, itemPid));
        gAutoWait = 20;
        ps = 8;
        break;
    case 8:
        if (animationIsBusy(gDude)) break;
        // the NPC chosen at the start (known reachable from the spawn)
        if (npc != nullptr && !aimAt(npc)) fprintf(stderr, "PLAY: npc has no billboard to aim at\n");
        gAutoWait = 12;
        ps = 9;
        break;
    case 9:
        log("aimed at npc");
        saveShot("fp_hover");
        if (gHoverObj != nullptr && (gHoverObj == npc || FrmId(gHoverObj).objectType() == OBJ_TYPE_CRITTER)) {
            gUseReq = true;
            fprintf(stderr, "PLAY: E on '%s' (talk)\n", gHoverName);
        } else {
            fprintf(stderr, "PLAY: hover did not land on the npc\n");
        }
        waitFrames = 0;
        ps = 10;
        break;
    case 10:
        if (++waitFrames < 1000) break;
        fprintf(stderr, "PLAY: no dialogue after 1000 frames; done\n");
        fflush(stderr);
        exit(EXIT_SUCCESS);
    }
    (void)tag;
}

static void autoStep()
{
    if (!gAuto) return;
    if (gAutoWait > 0) {
        gAutoWait--;
        return;
    }
    if (gPlay) {
        autoPlayStep();
        return;
    }
    float dx0, dz0;
    hexGround(gDude->tile, 0, 0, &dx0, &dz0);
    const float kPi = static_cast<float>(M_PI);
    switch (gAutoStage) {
    case 0: // first person
        gFree = false;
        autoFacing();
        gCam.pitch = -0.05f;
        gAutoWait = 6;
        gAutoStage = 1;
        break;
    case 1:
        saveShot("fp");
        gFree = true;
        // Overview from the original camera side, high up.
        gCam.x = dx0 + sinf(gOrigCamAngle + kPi / 2) * 0 + cosf(gOrigCamAngle) * 22;
        gCam.z = dz0 + sinf(gOrigCamAngle) * 22;
        gCam.y = 24;
        gCam.yaw = atan2f(dz0 - gCam.z, dx0 - gCam.x);
        gCam.pitch = -0.95f;
        gAutoWait = 6;
        gAutoStage = 2;
        break;
    case 2:
        saveShot("overview");
        gRoofs = true;
        gAutoWait = 6;
        gAutoStage = 3;
        break;
    case 3:
        saveShot("overview_roofs");
        gRoofs = false;
        {
            float cx, cz;
            Object* c = nearestCritter(&cx, &cz);
            if (c != nullptr) {
                // Stand 5 units away on the original-camera side of the critter.
                gCam.x = cx + cosf(gOrigCamAngle) * 5.0f;
                gCam.z = cz + sinf(gOrigCamAngle) * 5.0f;
                gCam.y = 1.8f;
                gCam.yaw = atan2f(cz - gCam.z, cx - gCam.x);
                gCam.pitch = -0.05f;
                fprintf(stderr, "VIEW3D: critter shot at tile %d pid %d\n", c->tile, c->pid);
            } else {
                fprintf(stderr, "VIEW3D: no critter on this map\n");
                gCam.x = dx0 + 6;
                gCam.z = dz0 + 6;
                gCam.y = 2.5f;
                gCam.yaw = atan2f(dz0 - gCam.z, dx0 - gCam.x);
                gCam.pitch = -0.1f;
            }
        }
        gAutoWait = 6;
        gAutoStage = 4;
        break;
    case 4:
        saveShot("critter");
        // A second look at the critter from its side (rotation selection).
        {
            float cx, cz;
            Object* c = nearestCritter(&cx, &cz);
            if (c != nullptr) {
                float a = gOrigCamAngle + kPi / 2;
                gCam.x = cx + cosf(a) * 5.0f;
                gCam.z = cz + sinf(a) * 5.0f;
                gCam.yaw = atan2f(cz - gCam.z, cx - gCam.x);
            }
        }
        gAutoWait = 6;
        gAutoStage = 5;
        break;
    case 5:
        saveShot("critter_side");
        gFree = false;
        gCam.yaw = gRotAngle[gDude->rotation] + kPi / 2;
        gCam.pitch = 0;
        gAutoWait = 6;
        gAutoStage = 6;
        break;
    case 6:
        saveShot("fp_turned");
        gAutoStage = 7;
        gAutoWait = 2;
        break;
    case 7: // sky shots on an open map (F2_VIEW3D_MAP) and a roofed-over one (F2_VIEW3D_MAP2)
    case 12: {
        const char* env = getenv(gAutoStage == 7 ? "F2_VIEW3D_MAP" : "F2_VIEW3D_MAP2");
        if (env == nullptr || *env == '\0') {
            gAutoStage = 20;
            break;
        }
        char name[64];
        snprintf(name, sizeof(name), "%s", env);
        fprintf(stderr, "VIEW3D: loading map %s\n", name);
        int rc = mapLoadByName(name);
        fprintf(stderr, "VIEW3D: mapLoadByName rc=%d\n", rc);
        gAutoWait = 40;
        gAutoStage = gAutoStage == 7 ? 8 : 13;
        break;
    }
    case 8:
    case 9:
    case 10:
    case 11: {
        // 8 = prepare day; saves follow the stage that set the hour.
        static const float hrs[] = { 15.0f, 17.7f, 20.5f };
        static const char* names[] = { "sky_day", "sky_dusk", "sky_night" };
        if (gAutoStage > 8) saveShot(names[gAutoStage - 9]);
        if (gAutoStage == 11) {
            gAutoStage = 12;
            gAutoWait = 1;
            break;
        }
        gHourOv = hrs[gAutoStage - 8];
        gFree = true;
        gCam.x = dx0;
        gCam.z = dz0;
        gCam.y = kEyeHeight;
        {
            float phi = (gHourOv - 6.0f) / 12.0f * kPi;
            float sy = sinf(phi) * 0.85f;
            float sx = -cosf(phi), sz = -0.35f;
            float sgn = sy >= 0 ? 1.0f : -1.0f; // aim at the sun by day, the moon by night
            gCam.yaw = atan2f(sz * sgn, sx * sgn);
            float el = asinf(fabsf(sy) / sqrtf(sx * sx + sy * sy + sz * sz));
            gCam.pitch = el * 0.5f < 0.12f ? 0.12f : (el * 0.5f > 0.3f ? 0.3f : el * 0.5f);
        }
        gAutoWait = 6;
        gAutoStage++;
        break;
    }
    case 13:
        gHourOv = 12.0f;
        gFree = false;
        autoFacing();
        gCam.pitch = 0.1f;
        gAutoWait = 6;
        gAutoStage = 14;
        break;
    case 14:
        saveShot("interior");
        gAutoStage = 20;
        break;
    case 20:
        fprintf(stderr, "VIEW3D: auto done, avg frame %.2f ms over %d frames; scene verts %d batches %d walls %d critters %d items %d other %d\n",
            gFrameCount ? gFrameMsSum / gFrameCount : 0.0, gFrameCount, gSceneVerts, gSceneBatches, gSceneObjs[0], gSceneObjs[1], gSceneObjs[2], gSceneObjs[3]);
        fflush(stderr);
        exit(EXIT_SUCCESS);
    }
}


// ---------------------------------------------------------------------------
// Sky state: everything comes from the live engine clock, the engine's ambient
// light level and generic map data (roof coverage). No map names, no art lists.
// ---------------------------------------------------------------------------

struct SkyState {
    bool interior = false;
    float hour = 12;
    float day = 1, night = 0;
    float zen[3], hor[3], sun[3], moon[3];
    float tint[3];
    float fogDens = 0.012f;
    float ambientNorm = 1;
};

static float smooth01(float a, float b, float x)
{
    float t = (x - a) / (b - a);
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    return t * t * (3 - 2 * t);
}

static void mix3(float* out, const float* a, const float* b, float t)
{
    for (int i = 0; i < 3; i++) out[i] = a[i] + (b[i] - a[i]) * t;
}

// Interior / underground signal. Fallout has NO explicit indoor/outdoor flag
// (darkness is 1 on every map, ambient light is set by each map's script), so
// the signal is derived from generic data. No sky if ANY of:
//   - roof coverage > 0.5 (share of squares carrying a roof tile),
//   - floor coverage < 0.6 (carved cave: the rest of the grid is void),
//   - the dude is above/below elevation 0, or walled in: visible wall slabs
//     block all 6 hex directions from the dude within 40 hexes (dead-end
//     rooms and caves), or the map uses all 3 elevations (vault/bunker
//     complexes; measured: Vault 13 = 3, every open town = 1 or 2),
//   - the engine's ambient light is dim while the game clock says full day
//     (the map script holds the light down: cave/vault entrances).
// Measured values are logged in SPIKE-REPORT.md (F2 and Fallout Et Tu maps).
static bool mapIsRoofedOver(int elevation, float* ratioOut)
{
    int gw = tileView3dSquareGridWidth(), gh = tileView3dSquareGridHeight();
    int total = gw * gh, roofed = 0, floored = 0;
    for (int sq = 0; sq < total; sq++) {
        int f = tileView3dGetRoofFrame(elevation, sq);
        if (f > 1 && f != static_cast<int>(TileFrameId::Last)) roofed++;
        if (tileView3dGetFloorFrame(elevation, sq) > 1) floored++;
    }
    gFloorRatio = total > 0 ? static_cast<float>(floored) / static_cast<float>(total) : 0.0f;
    float ratio = total > 0 ? static_cast<float>(roofed) / static_cast<float>(total) : 0.0f;
    if (ratioOut) *ratioOut = ratio;
    int elevCount = 0;
    if ((gMapHeader.flags & MAP_HEADER_ELEVATION_0) == 0) elevCount++;
    if ((gMapHeader.flags & MAP_HEADER_ELEVATION_1) == 0) elevCount++;
    if ((gMapHeader.flags & MAP_HEADER_ELEVATION_2) == 0) elevCount++;
    int hhmm = gameTimeGetHour();
    float rh = static_cast<float>(hhmm / 100) + static_cast<float>(hhmm % 100) / 60.0f;
    float realDay = smooth01(-0.12f, 0.25f, sinf((rh - 6.0f) / 12.0f * static_cast<float>(M_PI)));
    float rawAmb = static_cast<float>(lightGetAmbientIntensity() - LIGHT_INTENSITY_MIN) / static_cast<float>(LIGHT_INTENSITY_MAX - LIGHT_INTENSITY_MIN);
    gElevCount = elevCount;
    return ratio > 0.5f || gFloorRatio < 0.6f || elevation > 0 || gBlockedDirs >= 6 || elevCount >= 3 || (realDay > 0.9f && rawAmb < 0.7f);
}

static void computeSky(SkyState& k, int elevation)
{
    static const float dayZ[3] = { 0.20f, 0.42f, 0.85f }, dayH[3] = { 0.80f, 0.72f, 0.55f }; // hazy wasteland horizon
    static const float nightZ[3] = { 0.008f, 0.012f, 0.045f }, nightH[3] = { 0.035f, 0.045f, 0.09f };
    static const float duskZ[3] = { 0.18f, 0.16f, 0.36f }, duskH[3] = { 1.0f, 0.48f, 0.20f };

    int hhmm = gameTimeGetHour();
    k.hour = static_cast<float>(hhmm / 100) + static_cast<float>(hhmm % 100) / 60.0f;
    if (gHourOv >= 0) k.hour = gHourOv;

    float ratio = 0;
    k.interior = mapIsRoofedOver(elevation, &ratio);

    float phi = (k.hour - 6.0f) / 12.0f * static_cast<float>(M_PI); // 0 = sunrise, pi = sunset
    float sy = sinf(phi);
    k.day = smooth01(-0.12f, 0.25f, sy);
    k.night = 1.0f - smooth01(-0.25f, 0.0f, sy);
    float tw = expf(-sy * sy / 0.03f);

    float sx = -cosf(phi), sz = -0.35f, sh = sy * 0.85f;
    float l = sqrtf(sx * sx + sh * sh + sz * sz);
    k.sun[0] = sx / l; k.sun[1] = sh / l; k.sun[2] = sz / l;
    for (int i = 0; i < 3; i++) k.moon[i] = -k.sun[i];

    float z0[3], h0[3];
    mix3(z0, nightZ, dayZ, k.day);
    mix3(h0, nightH, dayH, k.day);
    mix3(k.zen, z0, duskZ, tw * 0.8f);
    mix3(k.hor, h0, duskH, tw * 0.8f);

    // Ambient level: the engine's own value, or a synthetic one while the debug
    // hour override is active (scripts drive the real value in the live game).
    float amb = static_cast<float>(lightGetAmbientIntensity() - LIGHT_INTENSITY_MIN) / static_cast<float>(LIGHT_INTENSITY_MAX - LIGHT_INTENSITY_MIN);
    if (gHourOv >= 0) amb = 0.12f + 0.88f * k.day;
    amb = amb < 0 ? 0 : (amb > 1 ? 1 : amb);
    k.ambientNorm = amb;
    float s = 0.28f + 0.72f * amb;
    if (k.interior) {
        k.zen[0] = k.hor[0] = 0.012f; k.zen[1] = k.hor[1] = 0.012f; k.zen[2] = k.hor[2] = 0.018f;
        for (int i = 0; i < 3; i++) k.tint[i] = s;
        k.fogDens = 0.028f;
    } else {
        static const float cool[3] = { 0.72f, 0.82f, 1.12f }, warm[3] = { 1.0f, 1.0f, 1.0f };
        float c[3];
        mix3(c, cool, warm, k.day);
        for (int i = 0; i < 3; i++) k.tint[i] = s * c[i];
        k.fogDens = 0.012f;
    }
    TRACE("sky computed");
    if (gAuto) {
        static int last = -2;
        int key = (k.interior ? 100 : 0) + static_cast<int>(k.hour * 10) + 1000 * static_cast<unsigned char>(gMapHeader.name[0]) + 300000 * static_cast<unsigned char>(gMapHeader.name[3]);
        if (key != last) {
            last = key;
            fprintf(stderr, "VIEW3D: map %s elev %d sky hour %.2f interior %d (roof ratio %.3f floor ratio %.3f) ambient %.2f day %.2f night %.2f | darkness %d flags %x raw-ambient %d elevs %d blocked-dirs %d\n", gMapHeader.name, elevation, k.hour, k.interior ? 1 : 0, ratio, gFloorRatio, k.ambientNorm, k.day, k.night, gMapHeader.darkness, static_cast<int>(gMapHeader.flags), lightGetAmbientIntensity(), gElevCount, gBlockedDirs);
        }
    }
}

static GLint U(GLuint prog, const char* name) { return v3_glGetUniformLocation(prog, name); }

static void drawSky(const SkyState& k)
{
    v3_glDisable(GL_DEPTH_TEST);
    v3_glDisable(GL_CULL_FACE);
    v3_glUseProgram(gSkyProg);
    v3_glUniform3f(U(gSkyProg, "uRight"), gRightV[0], gRightV[1], gRightV[2]);
    v3_glUniform3f(U(gSkyProg, "uUp"), gUpV[0], gUpV[1], gUpV[2]);
    v3_glUniform3f(U(gSkyProg, "uFwd"), gFwdV[0], gFwdV[1], gFwdV[2]);
    v3_glUniform1f(U(gSkyProg, "uTanY"), tanf(70.0f * static_cast<float>(M_PI) / 180.0f / 2));
    v3_glUniform1f(U(gSkyProg, "uAspect"), static_cast<float>(gW) / static_cast<float>(gH));
    v3_glUniform3f(U(gSkyProg, "uZen"), k.zen[0], k.zen[1], k.zen[2]);
    v3_glUniform3f(U(gSkyProg, "uHor"), k.hor[0], k.hor[1], k.hor[2]);
    v3_glUniform3f(U(gSkyProg, "uSunDir"), k.sun[0], k.sun[1], k.sun[2]);
    v3_glUniform3f(U(gSkyProg, "uMoonDir"), k.moon[0], k.moon[1], k.moon[2]);
    v3_glUniform1f(U(gSkyProg, "uDay"), k.day);
    v3_glUniform1f(U(gSkyProg, "uNight"), k.night);
    v3_glUniform1f(U(gSkyProg, "uInterior"), k.interior ? 1.0f : 0.0f);
    v3_glBindVertexArray(gSkyVao);
    v3_glDrawArrays(GL_TRIANGLES, 0, 3);
    v3_glEnable(GL_DEPTH_TEST);
    v3_glEnable(GL_CULL_FACE);
}


// ---------------------------------------------------------------------------
// Control mode: picking, movement and actions go through the engine's own
// player commands (player_commands.h), the same ones a 2D mouse click uses.
// ---------------------------------------------------------------------------

static void groundToTile(float x, float z, int* tile)
{
    float X = x * 768.0f, Z = z * 768.0f;
    float dx = (48.0f * X + 32.0f * Z) / 1536.0f;
    float dy = (-12.0f * X + 24.0f * Z) / 1536.0f;
    *tile = tileFromScreenXY(static_cast<int>(gRefSx + dx), static_cast<int>(gRefSy + dy));
}

static void camRay(float* o, float* d)
{
    float cp = cosf(gCam.pitch);
    o[0] = gCam.x; o[1] = gCam.y; o[2] = gCam.z;
    d[0] = cp * cosf(gCam.yaw); d[1] = sinf(gCam.pitch); d[2] = cp * sinf(gCam.yaw);
}

static void updatePick()
{
    gHoverObj = nullptr;
    gHoverTile = -1;
    gHoverName[0] = '\0';
    float o[3], d[3];
    camRay(o, d);
    float best = 1e9f;
    for (const Pick& pk : gPicks) {
        float t = -1;
        if (pk.slab) {
            float ax = cosf(pk.a), az = sinf(pk.a), nx = -az, nz = ax;
            float lo[3] = { (o[0] - pk.cx) * ax + (o[2] - pk.cz) * az, o[1], (o[0] - pk.cx) * nx + (o[2] - pk.cz) * nz };
            float ld[3] = { d[0] * ax + d[2] * az, d[1], d[0] * nx + d[2] * nz };
            float lim0[3] = { -pk.hl, 0, -pk.ht }, lim1[3] = { pk.hl, pk.height, pk.ht };
            float tmin = 0.05f, tmax = 1e9f;
            bool ok = true;
            for (int i = 0; i < 3 && ok; i++) {
                if (fabsf(ld[i]) < 1e-7f) {
                    if (lo[i] < lim0[i] || lo[i] > lim1[i]) ok = false;
                } else {
                    float t0 = (lim0[i] - lo[i]) / ld[i], t1 = (lim1[i] - lo[i]) / ld[i];
                    if (t0 > t1) std::swap(t0, t1);
                    if (t0 > tmin) tmin = t0;
                    if (t1 < tmax) tmax = t1;
                    if (tmin > tmax) ok = false;
                }
            }
            if (ok) t = tmin;
        } else {
            float e1[3] = { pk.p[1][0] - pk.p[0][0], pk.p[1][1] - pk.p[0][1], pk.p[1][2] - pk.p[0][2] };
            float e2[3] = { pk.p[3][0] - pk.p[0][0], pk.p[3][1] - pk.p[0][1], pk.p[3][2] - pk.p[0][2] };
            float n[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
            float den = n[0] * d[0] + n[1] * d[1] + n[2] * d[2];
            if (fabsf(den) < 1e-7f) continue;
            float w[3] = { pk.p[0][0] - o[0], pk.p[0][1] - o[1], pk.p[0][2] - o[2] };
            t = (n[0] * w[0] + n[1] * w[1] + n[2] * w[2]) / den;
            if (t < 0.05f) continue;
            float h[3] = { o[0] + d[0] * t - pk.p[0][0], o[1] + d[1] * t - pk.p[0][1], o[2] + d[2] * t - pk.p[0][2] };
            float u = (h[0] * e1[0] + h[1] * e1[1] + h[2] * e1[2]) / (e1[0] * e1[0] + e1[1] * e1[1] + e1[2] * e1[2]);
            float v = (h[0] * e2[0] + h[1] * e2[1] + h[2] * e2[2]) / (e2[0] * e2[0] + e2[1] * e2[1] + e2[2] * e2[2]);
            if (u < 0 || u > 1 || v < 0 || v > 1) continue;
            if (pk.tex != nullptr) {
            int px = static_cast<int>(u * pk.tex->w), py = static_cast<int>(v * pk.tex->h);
            if (px >= pk.tex->w) px = pk.tex->w - 1;
            if (py >= pk.tex->h) py = pk.tex->h - 1;
            if (pk.tex->alpha[static_cast<size_t>(py) * pk.tex->w + px] == 0) continue; // empty pixel
            }
        }
        if (t > 0 && t < best) {
            best = t;
            gHoverObj = pk.obj;
        }
    }
    // Floor plane.
    if (d[1] < -1e-4f) {
        float t = -o[1] / d[1];
        if (t > 0 && t < 200.0f) groundToTile(o[0] + d[0] * t, o[2] + d[2] * t, &gHoverTile);
    }
    if (gHoverObj != nullptr) {
        const char* nm = objectGetName(gHoverObj);
        if (nm != nullptr) snprintf(gHoverName, sizeof(gHoverName), "%s", nm);
    }
}

static void setCapture(bool on)
{
    if (gAuto) { gCaptured = on; return; } // Xvfb test: no real pointer capture
    if (on != gCaptured) {
        SDL_SetRelativeMouseMode(on ? SDL_TRUE : SDL_FALSE);
        gCaptured = on;
    }
}

static void controlTick()
{
    bool combat = isInCombat();
    bool menu = isoIsDisabled();
    bool want = gControl && !combat && !menu;
    setCapture(want);
    gCombatBanner = gControl && combat;
    gMenuPause = gControl && menu;
    if (!gControl) return;
    updatePick();
    if (!want) {
        gUseReq = gLookReq = gClickReq = false;
        return;
    }

    bool shift = gKeys[SDL_SCANCODE_LSHIFT] || gKeys[SDL_SCANCODE_RSHIFT];
    if (gUseReq || gClickReq) {
        if (gHoverObj != nullptr) {
            playerPrimaryAction(gHoverObj);
        } else if (gClickReq && gHoverTile != -1) {
            playerMoveTo(gHoverTile, shift); // like a 2D click on the floor
        }
    } else if (gLookReq && gHoverObj != nullptr) {
        playerLook(gHoverObj);
    }
    gUseReq = gLookReq = gClickReq = false;

    // WASD: step to the neighbouring hex closest to the wanted direction.
    float fw = (gKeys[SDL_SCANCODE_W] ? 1.0f : 0.0f) - (gKeys[SDL_SCANCODE_S] ? 1.0f : 0.0f);
    float rt = (gKeys[SDL_SCANCODE_D] ? 1.0f : 0.0f) - (gKeys[SDL_SCANCODE_A] ? 1.0f : 0.0f);
    // Held keys walk toward a hex a few steps ahead so the walk animation runs
    // without stopping at every hex; a new target is only issued when the
    // direction changes or the player gets close. Releasing stops at once.
    static int walkDir = -1;
    static int walkTarget = -1;
    static bool walkRun = false;
    static int heldFrames = 0, idleFrames = 0, issues = 0;
    if (gDude == nullptr || gDude->tile == -1) return;
    if (fw == 0 && rt == 0) {
        if (heldFrames > 0 && getenv("F2_VIEW3D_WALKLOG")) {
            fprintf(stderr, "VIEW3D walk: held %d frames, idle %d, moves issued %d\n", heldFrames, idleFrames, issues);
        }
        heldFrames = idleFrames = issues = 0;
        if (walkDir != -1) {
            if (animationIsBusy(gDude)) reg_anim_clear(gDude);
            walkDir = -1;
            walkTarget = -1;
        }
        return;
    }
    {
        float vx = fw * cosf(gCam.yaw) + rt * -sinf(gCam.yaw);
        float vz = fw * sinf(gCam.yaw) + rt * cosf(gCam.yaw);
        float vl = sqrtf(vx * vx + vz * vz);
        vx /= vl;
        vz /= vl;
        float cx0, cz0;
        hexGround(gDude->tile, 0, 0, &cx0, &cz0);
        int bestDir = -1;
        float bestDot = 0.5f;
        for (int r = 0; r < 6; r++) {
            int t = tileGetTileInDirection(gDude->tile, static_cast<Rotation>(r), 1);
            if (t == -1) continue;
            float x, z;
            hexGround(t, 0, 0, &x, &z);
            float l = sqrtf((x - cx0) * (x - cx0) + (z - cz0) * (z - cz0));
            if (l < 1e-4f) continue;
            float dot = ((x - cx0) * vx + (z - cz0) * vz) / l;
            if (dot > bestDot) {
                bestDot = dot;
                bestDir = r;
            }
        }
        if (bestDir == -1) return;
        bool busy = animationIsBusy(gDude);
        heldFrames++;
        if (!busy) idleFrames++;
        bool near = walkTarget == -1 || tileDistanceBetween(gDude->tile, walkTarget) <= 1;
        if (bestDir == walkDir && shift == walkRun && busy && !near) return;
        if (bestDir == walkDir && shift == walkRun && busy && near && walkTarget == gDude->tile) return;
        for (int n = 4; n >= 1; n--) {
            int t = tileGetTileInDirection(gDude->tile, static_cast<Rotation>(bestDir), n);
            if (t == -1 || t == walkTarget && busy && bestDir == walkDir) continue;
            if (playerMoveTo(t, shift) == 0) {
                gMoveCount++;
                issues++;
                walkDir = bestDir;
                walkTarget = t;
                walkRun = shift;
                break;
            }
        }
    }
}

static const TextTex* textTexture(const char* str)
{
    auto it = gTextTex.find(str);
    if (it != gTextTex.end()) return &it->second;
    TextTex tt;
    int w = fontGetStringWidth(str) + 2, h = fontGetLineHeight() + 2;
    if (w > 2 && h > 2) {
        std::vector<unsigned char> idx(static_cast<size_t>(w) * h, 0);
        fontDrawText(idx.data() + w + 1, str, w - 2, w, COLOR_WHITE);
        std::vector<unsigned char> rgba(static_cast<size_t>(w) * h * 4, 0);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                unsigned char c = idx[y * w + x];
                unsigned char* o = &rgba[(y * w + x) * 4];
                if (c != 0) {
                    o[0] = static_cast<unsigned char>(_currentGammaTable[_cmap[c * 3 + 0] & 63] << 2);
                    o[1] = static_cast<unsigned char>(_currentGammaTable[_cmap[c * 3 + 1] & 63] << 2);
                    o[2] = static_cast<unsigned char>(_currentGammaTable[_cmap[c * 3 + 2] & 63] << 2);
                    o[3] = 255;
                }
            }
        // 1 px black outline for readability on any background.
        for (int y = 1; y < h - 1; y++)
            for (int x = 1; x < w - 1; x++) {
                if (rgba[(y * w + x) * 4 + 3] != 0) continue;
                bool near = false;
                for (int dy = -1; dy <= 1 && !near; dy++)
                    for (int dx = -1; dx <= 1; dx++)
                        if (rgba[((y + dy) * w + x + dx) * 4 + 3] == 255 && (rgba[((y + dy) * w + x + dx) * 4] + rgba[((y + dy) * w + x + dx) * 4 + 1] + rgba[((y + dy) * w + x + dx) * 4 + 2]) > 0) near = true;
                if (near) rgba[(y * w + x) * 4 + 3] = 255;
            }
        tt.id = uploadRgba(rgba.data(), w, h);
        tt.w = w;
        tt.h = h;
    }
    return &gTextTex.emplace(str, tt).first->second;
}

// HUD in pixels: crosshair, hovered name, banners. Depth and cull off.
static void drawOverlay()
{
    if (!gControl) return;
    v3_glDisable(GL_DEPTH_TEST);
    v3_glDisable(GL_CULL_FACE);
    v3_glUseProgram(gProg);
    const float ident[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    v3_glUniformMatrix4fv(gUMvp, 1, 0, ident);
    v3_glUniform3f(U(gProg, "uCam"), 0, 0, 0);
    v3_glUniform1f(U(gProg, "uFogDens"), 0);
    v3_glUniform3f(U(gProg, "uTint"), 1, 1, 1);
    v3_glBindVertexArray(gVao);
    v3_glBindBuffer(GL_ARRAY_BUFFER, gVbo);
    auto rect = [&](GLuint tex, float x0, float y0, float x1, float y1) { // pixels, origin top-left
        float nx0 = x0 * 2.0f / gW - 1, nx1 = x1 * 2.0f / gW - 1, ny0 = 1 - y0 * 2.0f / gH, ny1 = 1 - y1 * 2.0f / gH;
        float p[4][3] = { { nx0, ny0, 0 }, { nx1, ny0, 0 }, { nx1, ny1, 0 }, { nx0, ny1, 0 } };
        std::vector<Vertex> v;
        pushQuad(v, p, 1.0f);
        v3_glBindTexture(GL_TEXTURE_2D, tex);
        v3_glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(v.size() * sizeof(Vertex)), v.data(), GL_STREAM_DRAW);
        v3_glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(v.size()));
    };
    float cx = gW * 0.5f, cy = gH * 0.5f;
    bool active = !gCombatBanner && !gMenuPause;
    if (active) {
        rect(gWhiteTex, cx - 12, cy - 1, cx - 4, cy + 1);
        rect(gWhiteTex, cx + 4, cy - 1, cx + 12, cy + 1);
        rect(gWhiteTex, cx - 1, cy - 12, cx + 1, cy - 4);
        rect(gWhiteTex, cx - 1, cy + 4, cx + 1, cy + 12);
    }
    auto text = [&](const char* s, float tx, float ty, float scale) {
        const TextTex* t = textTexture(s);
        if (t == nullptr || t->id == 0) return;
        if (t->w * scale > gW - 16) scale = (gW - 16) / static_cast<float>(t->w);
        float w = t->w * scale, h = t->h * scale;
        rect(t->id, tx - w / 2, ty, tx + w / 2, ty + h);
    };
    v3_glEnable(GL_BLEND);
    v3_glBlendFunc(0x302, 0x303);
    if (gCombatBanner) text("COMBAT: use the 2D view", cx, 40, 3.0f);
    else if (gMenuPause) text("PAUSED: 2D menu open", cx, 40, 3.0f);
    else if (gHoverName[0] != '\0') text(gHoverName, cx, cy + 24, 2.5f);
    if (!gFloatText.empty() && SDL_TICKS_PASSED(SDL_GetTicks(), gFloatUntil)) gFloatText.clear();
    if (!gFloatText.empty() && !gCombatBanner) text(gFloatText.c_str(), cx, gH - 60.0f, 2.0f);
    v3_glDisable(GL_BLEND);
    v3_glEnable(GL_DEPTH_TEST);
    v3_glEnable(GL_CULL_FACE);
}

void view3dTick()
{
    static bool init = false;
    static int ticks = 0;
    if (!init) {
        init = true;
        const char* a = getenv("F2_VIEW3D_AUTO");
        if (a != nullptr && *a != '\0') {
            gAuto = true;
            gShotDir = a;
            gPlay = getenv("F2_VIEW3D_PLAY") != nullptr;
        }
    }

    if (gAuto) {
        static int n = 0;
        if (++n % 100 == 1) fprintf(stderr, "VIEW3D: tick %d dude=%p tile=%d\n", n, (void*)gDude, gDude ? gDude->tile : -9);
    }

    if (gAuto && gWin == nullptr && gDude != nullptr && gDude->tile != -1) {
        if (++ticks > 200) {
            toggleWindow();
            gAutoWait = 20;
            fprintf(stderr, "VIEW3D: auto-opened window\n");
        }
    }

    if (gWin == nullptr) return;
    if (gDude == nullptr || gDude->tile == -1) return;

    Uint64 t0 = SDL_GetPerformanceCounter();
    float dt = static_cast<float>(t0 - gLastTicks) / static_cast<float>(SDL_GetPerformanceFrequency());
    gLastTicks = t0;
    if (dt > 0.1f) dt = 0.1f;

    SDL_Window* prevWin = SDL_GL_GetCurrentWindow();
    SDL_GLContext prevCtx = SDL_GL_GetCurrentContext();
    SDL_GL_MakeCurrent(gWin, gCtx);

    SDL_GL_GetDrawableSize(gWin, &gW, &gH);

    updateCamera(dt);

    // Auto mode places the camera before the scene is built; the shot is taken
    // on the frame after (autoStep waits a few frames).
    Batches batches;
    for (int& n : gSceneObjs) n = 0;
    buildScene(batches);
    TRACE("scene built");
    controlTick();
    autoStep();
    TRACE("autostep");

    v3_glViewport(0, 0, gW, gH);
    SkyState sky;
    computeSky(sky, gDude->elevation);
    v3_glClearColor(sky.hor[0], sky.hor[1], sky.hor[2], 1.0f);
    v3_glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    v3_glFrontFace(0x900); // GL_CW: quads are written top-left, top-right, bottom-right
    float mvp[16];
    buildMvp(mvp);
    drawSky(sky); // first, depth test off
    v3_glEnable(GL_DEPTH_TEST);
    v3_glEnable(GL_CULL_FACE);
    v3_glUseProgram(gProg);
    v3_glUniform3f(U(gProg, "uCam"), gCam.x, gCam.y, gCam.z);
    v3_glUniform3f(U(gProg, "uFogCol"), sky.hor[0], sky.hor[1], sky.hor[2]);
    v3_glUniform1f(U(gProg, "uFogDens"), sky.fogDens);
    v3_glUniform3f(U(gProg, "uTint"), sky.tint[0], sky.tint[1], sky.tint[2]);
    v3_glUniformMatrix4fv(gUMvp, 1, 0, mvp);
    v3_glBindVertexArray(gVao);
    v3_glBindBuffer(GL_ARRAY_BUFFER, gVbo);

    TRACE("pre-draw");
    int verts = 0;
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1) {
            v3_glEnable(GL_BLEND);
            v3_glBlendFunc(0x302, 0x303); // SRC_ALPHA, ONE_MINUS_SRC_ALPHA
            v3_glDepthMask(0);
        }
        for (auto& kv : batches) {
            if ((gTranslucent.count(kv.first) != 0) != (pass == 1)) continue;
            v3_glBindTexture(GL_TEXTURE_2D, kv.first);
            v3_glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(kv.second.size() * sizeof(Vertex)), kv.second.data(), GL_STREAM_DRAW);
            v3_glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(kv.second.size()));
            verts += static_cast<int>(kv.second.size());
        }
    }
    v3_glDepthMask(1);
    v3_glDisable(GL_BLEND);
    drawOverlay();
    TRACE("drawn");
    gSceneVerts = verts;
    gSceneBatches = static_cast<int>(batches.size());

    if (gKeys[SDL_SCANCODE_P] && gAuto == false) {
        gKeys[SDL_SCANCODE_P] = false;
        saveShot(nullptr);
    }

    SDL_GL_SwapWindow(gWin);
    TRACE("swapped");

    if (prevCtx != nullptr) {
        SDL_GL_MakeCurrent(prevWin, prevCtx);
    }

    double ms = 1000.0 * static_cast<double>(SDL_GetPerformanceCounter() - t0) / static_cast<double>(SDL_GetPerformanceFrequency());
    gFrameMsSum += ms;
    gFrameCount++;
    if (gFrameCount % 120 == 0) {
        debugPrint("VIEW3D: avg %.2f ms/frame (scene %d verts, %d batches)\n", gFrameMsSum / gFrameCount, gSceneVerts, gSceneBatches);
    }
}

bool view3dHandleEvent(SDL_Event* e)
{
    // F11 (either window) opens and closes the 3D view.
    // ` (backtick) too: some desktops and keyboards never pass F11 on.
    if (e->type == SDL_KEYDOWN && (e->key.keysym.scancode == SDL_SCANCODE_F11 || e->key.keysym.scancode == SDL_SCANCODE_GRAVE)) {
        debugPrint("VIEW3D: toggle key %d\n", e->key.keysym.scancode);
        if (!e->key.repeat) toggleWindow();
        return true;
    }

    if (gWin == nullptr) return false;

    // A 2D menu (dialogue, inventory, barter, Pip-Boy...) disables the iso view:
    // let go of the pointer so the 2D window can be used.
    if (gControl && gCaptured && isoIsDisabled()) setCapture(false);

    switch (e->type) {
    case SDL_WINDOWEVENT:
        if (e->window.windowID == gWinId) {
            if (e->window.event == SDL_WINDOWEVENT_CLOSE) closeWindow();
            return true;
        }
        // Focus moving from the game window to the 3D window must not pause
        // the game (the input pump treats a lost focus as "app inactive").
        if (e->window.event == SDL_WINDOWEVENT_FOCUS_LOST && SDL_GetKeyboardFocus() == gWin) {
            return true;
        }
        return false;
    case SDL_KEYDOWN:
    case SDL_KEYUP:
        if (e->key.windowID != gWinId) return false;
        {
            bool down = e->type == SDL_KEYDOWN;
            SDL_Scancode sc = e->key.keysym.scancode;
            if (sc < SDL_NUM_SCANCODES) gKeys[sc] = down;
            // WASD in first person starts control mode by itself (no Tab needed).
            if (down && !gControl && !gFree
                && (sc == SDL_SCANCODE_W || sc == SDL_SCANCODE_A || sc == SDL_SCANCODE_S || sc == SDL_SCANCODE_D)) {
                gControl = true;
            }
            if (down && !e->key.repeat) {
                if (sc == SDL_SCANCODE_F) {
                    gFree = !gFree;
                    if (gFree && gDude != nullptr) {
                        // Free-fly starts from the first-person eye.
                    }
                } else if (sc == SDL_SCANCODE_R) {
                    gRoofs = !gRoofs;
                } else if (sc == SDL_SCANCODE_TAB) {
                    gControl = !gControl;
                    if (gControl) gFree = false;
                    if (!gControl) setCapture(false);
                } else if (sc == SDL_SCANCODE_E && gControl) {
                    gUseReq = true;
                } else if (sc == SDL_SCANCODE_Q && gControl) {
                    gLookReq = true;
                } else if (sc == SDL_SCANCODE_H) {
                    // Debug: cycle the sky hour (live clock -> 6 -> 12 -> 17.7 -> 21 -> 1 -> live).
                    static const float hours[] = { 6.0f, 12.0f, 17.7f, 21.0f, 1.0f, -1.0f };
                    static int hi = 0;
                    gHourOv = hours[hi];
                    hi = (hi + 1) % 6;
                } else if (sc == SDL_SCANCODE_ESCAPE) {
                    closeWindow();
                }
            }
        }
        return true;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
        if (e->button.windowID != gWinId) return false;
        if (gControl) {
            if (e->type == SDL_MOUSEBUTTONDOWN && gCaptured) {
                if (e->button.button == SDL_BUTTON_LEFT) gClickReq = true;
                if (e->button.button == SDL_BUTTON_RIGHT) gLookReq = true;
            }
            return true;
        }
        if (e->button.button == SDL_BUTTON_RIGHT) {
            gLook = e->type == SDL_MOUSEBUTTONDOWN;
            SDL_SetRelativeMouseMode(gLook ? SDL_TRUE : SDL_FALSE);
        }
        return true;
    case SDL_MOUSEMOTION:
        if (e->motion.windowID != gWinId) return false;
        if (gLook || (gControl && gCaptured)) {
            gCam.yaw += e->motion.xrel * 0.0025f;
            gCam.pitch -= e->motion.yrel * 0.0025f;
            if (gCam.pitch > 1.5f) gCam.pitch = 1.5f;
            if (gCam.pitch < -1.5f) gCam.pitch = -1.5f;
        }
        return true;
    case SDL_MOUSEWHEEL:
        return e->wheel.windowID == gWinId;
    default:
        return false;
    }
}

// The engine's 2D screens (dialogue, inventory, loot, barter, Pip-Boy) run
// their own loops in the game window, which the 3D window covers. Hide the 3D
// window while they are open and bring it back after.
void view3dIsoChanged(bool enabled)
{
    static bool hiddenByMenu = false;
    if (getenv("F2_VIEW3D_WALKLOG")) fprintf(stderr, "VIEW3D: iso %s\n", enabled ? "enabled" : "disabled");
    if (gWin == nullptr) return;
    if (!enabled) {
        if (hiddenByMenu) return;
        setCapture(false);
        memset(gKeys, 0, sizeof(gKeys));
        SDL_HideWindow(gWin);
        SDL_RaiseWindow(gSdlWindow);
        hiddenByMenu = true;
        fprintf(stderr, "VIEW3D: hidden for a 2D screen\n");
    } else if (hiddenByMenu) {
        SDL_ShowWindow(gWin);
        SDL_RaiseWindow(gWin);
        hiddenByMenu = false;
        fprintf(stderr, "VIEW3D: shown again\n");
    }
}

// Floating lines (NPC barks, "You cannot get there") are drawn only in the 2D
// view; repeat the newest one at the bottom of the 3D window.
void view3dFloatText(Object* owner, const char* str)
{
    if (str == nullptr || str[0] == '\0') return;
    std::string line;
    if (owner != nullptr && owner != gDude) {
        const char* name = objectGetName(owner);
        if (name != nullptr && name[0] != '\0') line = std::string(name) + ": ";
    }
    line += str;
    gFloatText = line;
    gFloatUntil = SDL_GetTicks() + 3500 + 40 * static_cast<Uint32>(strlen(str));
}

} // namespace fallout

#endif // F2_VIEW3D
