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

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <unordered_map>
#include <vector>

#include "art.h"
#include "color.h"
#include "debug.h"
#include "lodepng.h"
#include "map.h"
#include "object.h"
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

#define GL_FUNCS(X)                                                                                         \
    X(void, glClear, (GLbitfield))                                                                          \
    X(void, glClearColor, (GLfloat, GLfloat, GLfloat, GLfloat))                                             \
    X(void, glEnable, (GLenum))                                                                             \
    X(void, glFrontFace, (GLenum))                                                                          \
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
    X(void, glUniform1i, (GLint, GLint))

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
};

struct Cam {
    float x = 0, y = kEyeHeight, z = 0;
    float yaw = 0; // radians, angle in the x/z plane of the look direction
    float pitch = 0;
};

static SDL_Window* gWin = nullptr;
static SDL_GLContext gCtx = nullptr;
static Uint32 gWinId = 0;
static GLuint gProg = 0, gVao = 0, gVbo = 0, gWhiteTex = 0;
static GLint gUMvp = -1;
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
            tex.id = uploadRgba(rgba.data(), w, h);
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

static void pushBox(Batches& batches, GLuint tex, float cx, float cz, float half, float height)
{
    std::vector<Vertex>& out = batches[tex];
    const float x0 = cx - half, x1 = cx + half, z0 = cz - half, z1 = cz + half;
    // Four sides, each textured with the whole sprite, outward facing.
    {
        float p[4][3] = { { x0, height, z1 }, { x1, height, z1 }, { x1, 0, z1 }, { x0, 0, z1 } }; // +z
        pushQuad(out, p, 1.0f);
    }
    {
        float p[4][3] = { { x1, height, z0 }, { x0, height, z0 }, { x0, 0, z0 }, { x1, 0, z0 } }; // -z
        pushQuad(out, p, 0.75f);
    }
    {
        float p[4][3] = { { x1, height, z1 }, { x1, height, z0 }, { x1, 0, z0 }, { x1, 0, z1 } }; // +x
        pushQuad(out, p, 0.9f);
    }
    {
        float p[4][3] = { { x0, height, z0 }, { x0, height, z1 }, { x0, 0, z1 }, { x0, 0, z0 } }; // -x
        pushQuad(out, p, 0.65f);
    }
    // Top: flat grey.
    std::vector<Vertex>& top = batches[gWhiteTex];
    float p[4][3] = { { x0, height, z0 }, { x1, height, z0 }, { x1, height, z1 }, { x0, height, z1 } };
    pushQuad(top, p, 0.55f);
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

static void pushBillboard(Batches& batches, const Tex& t, float gx, float gz, float lift, float xShiftPx)
{
    float nx = gCam.x - gx, nz = gCam.z - gz;
    float len = sqrtf(nx * nx + nz * nz);
    if (len < 1e-4f) return;
    nx /= len;
    nz /= len;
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
}

#define TRACE(s) do { if (gAuto) { fprintf(stderr, "VIEW3D: trace %s\n", s); fflush(stderr);} } while (0)
static void buildScene(Batches& batches)
{
    TRACE("build start");
    int elevation = gDude != nullptr ? gDude->elevation : 0;

    // Reference point for the ground mapping, from the engine's own helper.
    squareTileToScreenXY(0, &gRefSx, &gRefSy, elevation);
    computeRotationAngles();

    // Floors (and optional roofs): one textured quad per square tile.
    int gw = tileView3dSquareGridWidth();
    int gh = tileView3dSquareGridHeight();
    for (int sq = 0; sq < gw * gh; sq++) {
        int frame = tileView3dGetFloorFrame(elevation, sq);
        if (frame >= 0) {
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
    // Objects.
    for (Object* obj = objectFindFirstAtElevation(elevation); obj != nullptr; obj = objectFindNextAtElevation()) {
        if ((obj->flags & OBJECT_HIDDEN) != 0 || obj->tile == -1) continue;
        FrmId frm(obj);
        ObjectType type = frm.objectType();
        if (type == OBJ_TYPE_MISC || type == OBJ_TYPE_INTERFACE || type == OBJ_TYPE_TILE || type == OBJ_TYPE_INVALID) continue;
        if (artIsObjectTypeHidden(type) != 0) continue;

        float gx, gz;
        hexGround(obj->tile, static_cast<float>(obj->x), static_cast<float>(obj->y), &gx, &gz);

        if (type == OBJ_TYPE_WALL) {
            const Tex* t = textureFor(frmKey(frm, obj->frame, 0), frm, obj->frame, ROTATION_NE);
            if (t != nullptr) {
                pushBox(batches, t->id, gx, gz, 0.8f, kWallHeight);
                gSceneObjs[0]++;
            }
            continue;
        }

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
                pushBillboard(batches, *t, gx, gz, -t->yOff / kPx, static_cast<float>(t->xOff));
                gSceneObjs[1]++;
            }
            continue;
        }

        const Tex* t = textureFor(frmKey(frm, obj->frame, obj->rotation), frm, obj->frame, obj->rotation);
        if (t != nullptr) {
            pushBillboard(batches, *t, gx, gz, -t->yOff / kPx, static_cast<float>(t->xOff));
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
                         "uniform mat4 mvp; out vec2 vuv; out float vsh;\n"
                         "void main(){ vuv=uv; vsh=sh; gl_Position=mvp*vec4(p,1.0); }\n";
static const char* kFs = "#version 330 core\n"
                         "in vec2 vuv; in float vsh; uniform sampler2D tex; out vec4 col;\n"
                         "void main(){ vec4 c=texture(tex,vuv); if(c.a<0.5) discard; col=vec4(c.rgb*vsh,1.0); }\n";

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

    gWin = SDL_CreateWindow("Fallout 2 Dualscreen - 3D view (spike)", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, gW, gH,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_SHOWN);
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
static void autoStep()
{
    if (!gAuto) return;
    if (gAutoWait > 0) {
        gAutoWait--;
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
        fprintf(stderr, "VIEW3D: auto done, avg frame %.2f ms over %d frames; scene verts %d batches %d walls %d critters %d items %d other %d\n",
            gFrameCount ? gFrameMsSum / gFrameCount : 0.0, gFrameCount, gSceneVerts, gSceneBatches, gSceneObjs[0], gSceneObjs[1], gSceneObjs[2], gSceneObjs[3]);
        fflush(stderr);
        exit(EXIT_SUCCESS);
    }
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
    autoStep();
    TRACE("autostep");

    v3_glViewport(0, 0, gW, gH);
    v3_glClearColor(0.05f, 0.06f, 0.09f, 1.0f);
    v3_glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    v3_glEnable(GL_DEPTH_TEST);
    v3_glFrontFace(0x900); // GL_CW: quads are written top-left, top-right, bottom-right
    v3_glEnable(GL_CULL_FACE);
    v3_glUseProgram(gProg);
    float mvp[16];
    buildMvp(mvp);
    v3_glUniformMatrix4fv(gUMvp, 1, 0, mvp);
    v3_glBindVertexArray(gVao);
    v3_glBindBuffer(GL_ARRAY_BUFFER, gVbo);

    TRACE("pre-draw");
    int verts = 0;
    for (auto& kv : batches) {
        v3_glBindTexture(GL_TEXTURE_2D, kv.first);
        v3_glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(kv.second.size() * sizeof(Vertex)), kv.second.data(), GL_STREAM_DRAW);
        v3_glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(kv.second.size()));
        verts += static_cast<int>(kv.second.size());
    }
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
    if (e->type == SDL_KEYDOWN && e->key.keysym.scancode == SDL_SCANCODE_F11) {
        if (!e->key.repeat) toggleWindow();
        return true;
    }

    if (gWin == nullptr) return false;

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
            if (down && !e->key.repeat) {
                if (sc == SDL_SCANCODE_F) {
                    gFree = !gFree;
                    if (gFree && gDude != nullptr) {
                        // Free-fly starts from the first-person eye.
                    }
                } else if (sc == SDL_SCANCODE_R) {
                    gRoofs = !gRoofs;
                } else if (sc == SDL_SCANCODE_ESCAPE) {
                    closeWindow();
                }
            }
        }
        return true;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
        if (e->button.windowID != gWinId) return false;
        if (e->button.button == SDL_BUTTON_RIGHT) {
            gLook = e->type == SDL_MOUSEBUTTONDOWN;
            SDL_SetRelativeMouseMode(gLook ? SDL_TRUE : SDL_FALSE);
        }
        return true;
    case SDL_MOUSEMOTION:
        if (e->motion.windowID != gWinId) return false;
        if (gLook) {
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

} // namespace fallout

#endif // F2_VIEW3D
