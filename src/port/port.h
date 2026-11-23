/* Portability layer shared by the game code and the SDL3 platform backend.
 *
 * - Fixed-width integer types. CodeWarrior's `long` was 32 bits; on LP64 hosts
 *   (Linux/macOS x86_64 and arm64) it is 64, so the decomp's s32/u32 typedefs
 *   are redefined on <stdint.h>.
 * - Endian helpers. GameCube data is big-endian.
 * - 32-bit handles. Game data stores pointers in 4-byte slots (files are
 *   relocated in place, structs are walked with raw offsets). On 64-bit hosts a
 *   pointer does not fit, so such slots hold a handle instead: an offset into
 *   the game heap arena, or an index into a table of registered static objects
 *   and functions. Use PTR()/HND() wherever the game turns a slot into a pointer
 *   or a pointer into a slot.
 */
#ifndef PORT_H
#define PORT_H

#include <stddef.h>
#include <stdint.h>

typedef int8_t s8;
typedef uint8_t u8;
typedef int16_t s16;
typedef uint16_t u16;
typedef int32_t s32;
typedef uint32_t u32;
typedef int64_t s64;
typedef uint64_t u64;
typedef float f32;
typedef double f64;
typedef int BOOL;
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile s32 vs32;
typedef volatile f32 vf32;

#ifdef __cplusplus
extern "C" {
#endif

/* ---- endianness ------------------------------------------------------- */

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define PORT_BIG_ENDIAN 1
#else
#define PORT_BIG_ENDIAN 0
#endif

static inline u16 bswap16(u16 v) { return __builtin_bswap16(v); }
static inline u32 bswap32(u32 v) { return __builtin_bswap32(v); }

/* Convert between big-endian (disc/GameCube) and host order. */
#if PORT_BIG_ENDIAN
#define BE16(v) ((u16)(v))
#define BE32(v) ((u32)(v))
#else
#define BE16(v) bswap16((u16)(v))
#define BE32(v) bswap32((u32)(v))
#endif

/* Load big-endian values from unaligned memory. */
static inline u16 Port_ReadBE16(const void *p) {
    const u8 *b = (const u8 *)p;
    return (u16)((b[0] << 8) | b[1]);
}
static inline u32 Port_ReadBE32(const void *p) {
    const u8 *b = (const u8 *)p;
    return ((u32)b[0] << 24) | ((u32)b[1] << 16) | ((u32)b[2] << 8) | b[3];
}
static inline f32 Port_ReadBEF32(const void *p) {
    union { u32 u; f32 f; } c;
    c.u = Port_ReadBE32(p);
    return c.f;
}

/* In-place swaps for whole arrays of 16/32-bit big-endian words. */
void Port_SwapArray16(void *p, size_t count);
void Port_SwapArray32(void *p, size_t count);

/* ---- 32-bit handles --------------------------------------------------- */

/* Arena handles start here so their numeric values (and alignment math done on
 * them) look like the GameCube's cached MEM1 addresses. */
#define PORT_ARENA_HANDLE_BASE 0x80000000u
/* Registered statics/functions get handles from here up to the arena base,
 * spaced so that `handle + fieldOffset` still resolves inside the object. */
#define PORT_STATIC_HANDLE_BASE 0x01000000u
#define PORT_STATIC_HANDLE_STRIDE 0x1000u

/* Past the game heap: the draw distance's heap (os.c Port_ExtraHeap). The
 * game heap stays PORT_ARENA_SIZE (port_internal.h) whatever it holds; a world's quadrant packs
 * are 0.5 - 5 MB each set, so this is room for every one of them. */
#define PORT_EXTRA_HEAP (32u << 20)
extern u8 *g_portArena;
extern u32 g_portArenaSize;

void *Port_HandleToPtrSlow(u32 h);
u32 Port_PtrToHandleSlow(const void *p);

static inline void *Port_HandleToPtr(u32 h) {
    if (h - PORT_ARENA_HANDLE_BASE < g_portArenaSize) {
        return g_portArena + (h - PORT_ARENA_HANDLE_BASE);
    }
    return h == 0 ? NULL : Port_HandleToPtrSlow(h);
}

static inline u32 Port_PtrToHandle(const void *p) {
    size_t off = (size_t)((const u8 *)p - g_portArena);
    if (off < g_portArenaSize) {
        return PORT_ARENA_HANDLE_BASE + (u32)off;
    }
    return p == NULL ? 0 : Port_PtrToHandleSlow(p);
}

/* PTR(h): 4-byte slot value -> pointer. HND(p): pointer -> 4-byte slot value. */
#define PTR Port_HandleToPtr
#define HND Port_PtrToHandle
/* Typed pointer from a slot value, e.g. P(Thing, car->target). */
#define P(type, h) ((type *)PTR(h))
/* An address given either as a pointer or as a 32-bit handle (decomp code
 * keeps object addresses in integers just as often as in pointers). */
static inline void *Port_AsPtr(const void *p) { return (void *)p; }
#define PORT_ADDR(a)                                                            \
    _Generic((a), signed char: Port_HandleToPtr, unsigned char: Port_HandleToPtr, \
             short: Port_HandleToPtr, unsigned short: Port_HandleToPtr,          \
             int: Port_HandleToPtr, unsigned int: Port_HandleToPtr,              \
             long: Port_HandleToPtr, unsigned long: Port_HandleToPtr,            \
             long long: Port_HandleToPtr, unsigned long long: Port_HandleToPtr,  \
             default: Port_AsPtr)(a)

/* Load/store a pointer through the address of a 4-byte slot, replacing the
 * decomp's *(T **)addr reads and writes. */
#define SLOT_LOAD(type, addr) ((type)PTR(*(u32 *)PORT_ADDR(addr)))
#define SLOT_STORE(addr, p) (*(u32 *)PORT_ADDR(addr) = HND(p))

/* Pointer fields in game structs. `T *field;` is declared `PTR32(T) field;`:
 * 4 bytes holding a handle, with the pointee type carried by a zero-length
 * array so GETP() can hand back a properly typed pointer. Being a union, any
 * use that skips GETP/SETP (arithmetic, comparison, assignment) fails to
 * compile instead of silently doing integer math on a handle. */
#define PTR32(T) union __attribute__((packed, aligned(4))) { u32 h; T *_t[0]; }
#define FPTR32(R, ARGS) union __attribute__((packed, aligned(4))) { u32 h; R(*_t[0]) ARGS; }
#define GETP(f) ((__typeof__((f)._t[0]))Port_HandleToPtr((f).h))
#define SETP(f, p) ((f).h = Port_PtrToHandle(p))

/* Size checks from the decomp only hold where pointers are 4 bytes. */
#if UINTPTR_MAX == 0xFFFFFFFFu
#define PORT_PTR32 1
#define PORT_ASSERT_SIZE32(cond, name) typedef char name[(cond) ? 1 : -1]
#else
#define PORT_PTR32 0
#define PORT_ASSERT_SIZE32(cond, name) typedef char name[1]
#endif

/* ---- diagnostics ------------------------------------------------------ */

/* These format through SDL (C99 conversions such as %zu everywhere); MinGW's
 * plain `printf` format checks Microsoft's runtime instead. */
#ifdef __MINGW32__
#define PORT_PRINTF(f, a) __attribute__((format(gnu_printf, f, a)))
#else
#define PORT_PRINTF(f, a) __attribute__((format(printf, f, a)))
#endif

void Port_Log(const char *fmt, ...) PORT_PRINTF(1, 2);
/* The position readout (hud.c): --show-position or HWVX_POSHUD=1. A human car tells it where it
 * is every frame (game/CarA.c); grid cell -1 when outside the collision grid. */
int Port_PosHudOn(void);
void Port_PosHudSet(int player, float x, float y, float z, float heading, float speed, int cx, int cy, int cz);

/* text_input.c: typing into a menu. */
void Port_TextInputStart(char *buf, size_t cap);
void Port_TextInputStop(void);
int Port_TextInputPaste(void);
void Port_LoadOnlineAddress(char *buf, size_t cap);
void Port_SaveOnlineAddress(const char *address);
void Port_TextCopy(const char *text);

/* tunnel.c: a Cloudflare quick tunnel to a local port. Start: 0 if there's no cloudflared
 * (or none can run here). Poll: 1 and its name when others can reach it, 0 until
 * then, -1 if it ended. */
int Port_TunnelAvailable(void);
int Port_TunnelStart(u16 port);
int Port_TunnelPoll(char *name, size_t size);
void Port_TunnelStop(void);
int Port_AllCheats(void);
/* port.c: the player's folder, SDL's pref path or HWVX_PREF_DIR (SDL_free it). */
char *Port_PrefPath(void);
/* fileio.c: `size` bytes to `path`, on the disk before it returns; `from`
 * renamed over `to`, replacing it (Windows too). 1 on success, else SDL_GetError. */
int Port_WriteFileSynced(const char *path, const void *data, size_t size);
int Port_ReplaceFile(const char *from, const char *to);
/* fileio.c: what was written to `io` is on the disk (SDL_FlushIO, then
 * fsync / FlushFileBuffers). 1 on success, else SDL_GetError. */
struct SDL_IOStream;
int Port_SyncIO(struct SDL_IOStream *io);
/* --reset-save (main_sdl.c): 1 when this boot starts from the default game
 * data (GameSetting_Init) and skips the autoload of the newest save;
 * GameSettings_PortAutoLoad reads it. */
int Port_ResetSave(void);
/* --gc-air-camera or HWVX_GC_AIR_CAMERA=1 (main_sdl.c): 1 brings back the
 * GameCube/PS2 check that ends a trigger's orbit camera (Camera_UpdatePosition
 * mode 28) when the player's car is tipped past 60 degrees with its wheels down
 * or stuck; 0 (default): the PC release's orbit, which always runs its course. */
int Port_GCAirCamera(void);
/* The stereo pan (main_sdl.c): --pc-pan, else HWVX_PC_PAN=1 or 0, else graphics.cfg
 * "stereo=pc|gc" (the launcher's Settings page). 1 pans voices with the PC release's
 * DirectSound law (far speaker -|pan / 4| hundredths of a dB: near hard pans) instead
 * of the GameCube/PS2 equal-power table (about 10 dB apart at the side);
 * game/Voice_.c SetVoiceVol_. 0 (default): the GameCube/PS2 pan. */
int Port_PCPan(void);
/* Data formats (dvd.c, game/Port_Data.c). The releases share the BrainCore
 * pack format and the file names; a data folder can mix them file by file.
 * dvd.c finds each file under its GameCube name first, then the others'. */
enum {
    PORT_DATA_GC,   /* .xgc: big-endian, GX geometry and textures */
    PORT_DATA_PC,   /* .xpc: little-endian, OpenGL triangle lists, DXT textures */
    PORT_DATA_PS2,  /* .xps: little-endian, VIF strips, paletted textures, SPU-ADPCM (Port_PS2.c) */
    PORT_DATA_COUNT
};
/* dvd.c: the release (PORT_DATA_*) whose packs the game runs on, from the
 * last pack opened; for the few places the releases' code differs. */
int Port_DataRelease(void);
/* dvd.c: is world or pack `name` (as the game names it: "WORLDS_\\MP_\\DRAG_\\race1l1",
 * with or without .xgc; a mod's or a custom world's own too) in the game data?
 * Not every release has every world: the PC has no multi-player drag. */
int Port_DataHasPack(const char *name);
/* proto.c: the PS2 prototype's packs loaded into the game being played
 * (game/Port_Proto.c). A pack file named with PORT_PROTO_PREFIX first
 * ("~hw_cars.xgc") is the prototype's (dvd.c: PORT_DATA_PS2, its own layout,
 * archive version 177/179). The import mode the player picked: */
enum { PORT_PROTO_OFF, PORT_PROTO_CARS, PORT_PROTO_ADDED, PORT_PROTO_REPLACE, PORT_PROTO_MODES };
#define PORT_PROTO_PREFIX '~'
int Port_ProtoMode(void);
/* The prototype's folder (its XPS/ENGLISH or the folder holding it), or NULL. */
const char *Port_ProtoRoot(void);
const char *Port_ProtoModeKey(int mode);
/* Its files' names and sizes hashed, 16 hex digits ("" with none): online play's check
 * that two machines load the same prototype. */
const char *Port_ProtoIdentity(void);
/* sources.cfg's "key=" value (SDL_free it), or NULL. */
char *Port_ProtoSetting(const char *key);
int Port_ProtoModeNamed(const char *key);
/* fileName without the prefix if it names a prototype file, else NULL. */
const char *Port_ProtoName(const char *fileName);
/* Texture slots (Gfx_TextureHandler.c): the release's 0x1FF, or with the
 * prototype's content PORT_MAX_TEXTURES, which the tables indexed by a
 * texture id are sized for (its shared packs come on top of the release's,
 * and a race with a prototype car went past 0x1FF: every texture after the
 * last slot landed in that one). */
#define PORT_MAX_TEXTURES 0x7FF
/* Every slot of PORT_MAX_TEXTURES from now on (Gfx_TextureHandler.c): two world packs at once. */
void Port_TexturesWiden(void);
/* Past them, the port's button prompt atlases (game/Port_Prompts.c): texture objects only. */
#define PORT_PROMPT_TEXTURES 16
/* Past those, a mod's own pictures (game/Port_ModImages.c): texture objects only. */
#define PORT_MOD_IMAGE_TEXTURES 32
/* The PC release's texture formats (pack header u16 0) as Texture.format
 * (Render_Texture_.c) once Port_Data.c has read them: PORT_TEX_PC | format,
 * clear of the GameCube's 0-4. gx_tex.c decodes them as port-only GX formats,
 * GX_TF_PORT | format. */
enum {
    PORT_TEX_PC = 0x100,
    PORT_TEX_PC_RGB8 = 0,       /* RGB888, row-major */
    PORT_TEX_PC_RGBA8 = 1,      /* RGBA8888, row-major */
    PORT_TEX_PC_DXT1 = 4,       /* drawn as RGB: the PC uploads it without alpha */
    PORT_TEX_PC_DXT5 = 5,
    GX_TF_PORT = 0x40,
};
static inline int Port_PCTextureGXFormat(u32 texFormat) {
    return GX_TF_PORT | (int)(texFormat & 0xF);
}
/* gfx_settings.c: draw the PC release's textures with the GameCube's colours
 * (its texels are the PC's squared, gc = pc * pc / 255), or as the PC drew
 * them. graphics.cfg "pctextures=gc|pc", HWVX_PC_TEXTURES overrides. */
int Port_PCTexturesLookGC(void);
/* gfx_settings.c: leave the main menu as the release has it (no Quit Game or
 * Online rows, src/game/Port_Menu.c). graphics.cfg "mainmenu=original|port",
 * HWVX_ORIGINAL_MAINMENU=1|0 overrides. */
int Port_OriginalMainMenu(void);
/* gfx_settings.c: split screen draws every model one LOD level coarser, as
 * the GameCube did (Gfx_GeometryHandler.c). Default off: full detail, as the
 * PC release at high Geometry Quality. graphics.cfg "splitlod=full|gc",
 * HWVX_SPLITSCREEN_LOD=gc|full overrides. */
int Port_SplitScreenCoarseLOD(void);
/* gfx_settings.c: the draw distance the player chose (PORT_DRAWDIST_*):
 * graphics.cfg "drawdist=normal|far|all", HWVX_DRAWDIST=normal|far|all
 * overrides. What a frame actually uses is Port_DrawDistLevel
 * (src/game/Port_DrawDist.c): Normal in demos, playback and online play. */
enum { PORT_DRAWDIST_NORMAL, PORT_DRAWDIST_FAR, PORT_DRAWDIST_ALL };
int Port_DrawDistSetting(void);
/* os.c: the draw distance's own heap, the arena's last PORT_EXTRA_HEAP bytes,
 * so its quadrant copies never move or crowd the game's allocations. */
int Port_ExtraHeap(void);
void Port_HeapUsage(int heap, u32 *inUse, u32 *size);
/* The largest texture the port draws: 2048 (OpenGL ES 3.0's guaranteed size,
 * so every renderer takes it), the full mip chain 12 levels. The retail data's
 * textures are at most 256 x 256 on every release (measured with tools/asset_stats.py,
 * since removed; git history keeps it); the
 * game's own cap was 512 (Render_Texture_.c), GX_TexGet's 1024. */
#define PORT_MAX_TEX_SIZE 2048
#define PORT_MAX_TEX_LEVELS 12
size_t Port_HeapPeak(int heap);   /* the most a heap has had in use */
u32 Port_GameHeapMB(void);         /* the game heap's size, MB */

/* Keyboard (pad.c): the keys the game reads, as bits (1 << PORT_KEY_*).
 * src/game/Port_Keyboard.c turns them into the PC release's controls. */
enum {
    PORT_KEY_UP, PORT_KEY_DOWN, PORT_KEY_LEFT, PORT_KEY_RIGHT, PORT_KEY_ENTER, PORT_KEY_ESCAPE,
    PORT_KEY_SPACE, PORT_KEY_CTRL, PORT_KEY_SHIFT, PORT_KEY_A, PORT_KEY_D, PORT_KEY_W, PORT_KEY_S,
    PORT_KEY_GRAVE, PORT_KEY_X,
};
u32 Port_KeyboardKeys(void);
/* Mouse steering (pad.c), the PC release's, off by default: graphics.cfg
 * "mousesteer=on|off", HWVX_MOUSESTEER=1|0 overrides. The game side
 * (src/game/Port_Keyboard.c) says each input frame whether the player is
 * racing (the mouse is captured, in relative mode, only then and only while
 * the window has the focus) and takes what the mouse did since the last
 * frame: the motion in pixels and the buttons held (PORT_MOUSE_*). */
enum { PORT_MOUSE_LEFT = 1, PORT_MOUSE_RIGHT = 2 };
int Port_MouseSteerOn(void);
void Port_MouseSteerWant(int racing);
u32 Port_MouseSteerRead(f32 *dx, f32 *dy);
/* The two physics guards below share one rule. Each is a row on the launcher's Settings page and
 * is off by default; and each is on whatever the row says in a round with more cars than
 * PORT_PHYSICS_GUARD_CARS. That is where the release's own physics stops holding up: the release
 * puts at most 7 cars in an arena (four player slots with its 3 AI opponents, or one player with
 * the 6 AI tiles a Battle world offers), and measured at 16 (one player and 15 AI) its substep
 * loop runs its 102 sub-steps out in 598 frames of 3,000, frames take 218 ms, and cars end up
 * 1,600 units under the level (HWVX-SDL/docs-pending/battle-car-ceiling.md). The game says how
 * many cars a round has as it starts it (State_GamePlay.c). */
#define PORT_PHYSICS_GUARD_CARS 8
void Port_SetRoundCars(u32 cars);
u32 Port_RoundCars(void);
/* 1 when it is the car count, and not the Settings rows, that has the guards on (the log lines
 * in game/ThingManager.c say so). */
int Port_PhysicsGuardsImplied(void);
/* The physics jam fix (port.c; game/CarA.c sweeps the car's box corners, game/ThingManager.c
 * moves the things in substeps), off by default: graphics.cfg "jamfix=on|off" and the launcher's
 * Settings page, HWVX_JAMFIX=1|0 wins over both the row and the car count, for one run. A car
 * wedged between two things jams the substep loop, and the loop then measures the position's own
 * rounding as a speed, which the impulse solver amplifies until the car is launched off the level
 * (HWVX-SDL/docs-pending/atom-blaster-oob-jam.md). Off, the collision code is the release's
 * exactly. On: a corner that has not moved past that rounding is resting, a corner velocity over
 * what the car's speed and spin account for is taken back to it, a substep shorter than a real
 * slice of the frame counts as no progress and the wedged frame stops spending its budget on
 * them, and a frame that runs its 102 substeps out caps the cars' speed and spin instead of
 * launching them. */
int Port_JamFixOn(void);
/* The out-of-world guard (game/Port_FallGuard.c), off by default: graphics.cfg "fallfix=on|off"
 * and the launcher's Settings page, and the same car-count rule as the jam fix, with
 * HWVX_FALLFIX=1|0 winning over both for one run. A car that has gone below the world's collision
 * grid, or 10,000 units from its centre, is put back on its start tile: the release only recovers
 * a car like that where the level's data has a kill plane (a Teleporter with flag bit 4), and
 * worlds from Underworld to five of the Battle arenas have none. */
int Port_FallFixOn(void);
/* Button prompts (pad.c; game/Port_Prompts.c draws them). The setting: graphics.cfg
 * "prompts=" (g_port.prompts, the launcher's Controls), --prompts NAME and HWVX_PROMPTS=NAME
 * win for one run; names auto, original, xbox, ps, switch, keyboard. Auto follows the device
 * last pressed on the port (port 1: the keyboard or the first pad). */
enum { PORT_PROMPTS_AUTO, PORT_PROMPTS_ORIGINAL, PORT_PROMPTS_XBOX, PORT_PROMPTS_PS, PORT_PROMPTS_SWITCH,
       PORT_PROMPTS_KEYBOARD, PORT_PROMPTS_COUNT };
/* The glyphs of assets/prompts/prompts.bin, in its order (tools/xdlrs prompts_art.rs GLYPHS). */
enum { PORT_GLYPH_XBOX_A, PORT_GLYPH_XBOX_B, PORT_GLYPH_XBOX_X, PORT_GLYPH_XBOX_Y, PORT_GLYPH_PS_CROSS,
       PORT_GLYPH_PS_CIRCLE, PORT_GLYPH_PS_SQUARE, PORT_GLYPH_PS_TRIANGLE, PORT_GLYPH_SWITCH_A,
       PORT_GLYPH_SWITCH_B, PORT_GLYPH_SWITCH_X, PORT_GLYPH_SWITCH_Y, PORT_GLYPH_KEY_ENTER,
       PORT_GLYPH_KEY_ESCAPE, PORT_GLYPH_KEY_X, PORT_GLYPH_COUNT };
int Port_PromptsByName(const char *name);       /* PORT_PROMPTS_*, -1: not one */
const char *Port_PromptsName(int prompts);
void Port_PromptsOverride(int prompts);         /* --prompts NAME (main_sdl.c) */
/* The style for an interface read by `port` (0-3; -1 any: the device last pressed anywhere),
 * never AUTO, and unless ORIGINAL the glyphs (PORT_GLYPH_*) of confirm, back and details: the
 * device's labels of the buttons pad.c reads as A, B and X (SOUTH, EAST, WEST), Enter, Escape, X. */
int Port_PromptStyle(int port, int glyphs[3]);
/* game/Port_Prompts.c: a loaded texture slot, noted if it is a button atlas, forgotten when
 * unloaded; the texture to draw in place of `tex` (the prompts' own when it is an atlas and
 * the style is not Original), for the interface being drawn (Port_PromptsInterface: its
 * Interface.input, returning the previous port for Port_PromptsRestore). */
void Port_PromptsNote(u16 id);
void Port_PromptsForget(u16 id);
u16 Port_PromptTexture(u16 tex);
int Port_PromptsInterface(s32 input);
void Port_PromptsRestore(int old);
/* game/Port_ModImages.c: the texture of a mod's own picture ("@mod\\<id>\\<path>.png", an
 * entry's thumbnail in ids.lock), made at the size of texture `like` (the base picture it stands
 * in for), or -1 (not one, or not loadable: logged once). */
s32 Port_ModImageTexture(const char *link, s32 like);
/* port.c: a repeatable run (HWVX_DETERMINISTIC, HWVX_SEED, HWVX_FIXEDSTEP):
 * the random seed to use (fallback when none is set), and the fixed frame
 * step in microseconds (0: measured time). */
u32 Port_Seed(u32 fallback);
u32 Port_FixedStepUs(void);
/* The keys the operating system repeated (key-down events with the repeat
 * flag) since the last call, as the same bits; reading clears them. The PC
 * release's menus step once per such repeat (its WM_KEYDOWN path). */
u32 Port_KeyboardRepeats(void);
/* Widescreen (gx_draw.c): how much wider (wx) and taller (wy) than 4:3 the
 * game's single view is drawn; 1, 1 in split screen. The game's culling and
 * on-screen tests (Render_SetClipPlanes, isInWindow) widen by these. */
void Port_ViewWiden(f32 *wx, f32 *wy);

/* Display-list cache (gx_fifo.c): the GX layer decodes each display list once
 * and keeps the result, including the vertices it read out of game memory. Game
 * memory that is rewritten or reused - a pack swapped into place, a freed heap
 * block - has to be reported here, or a cached decode keeps serving what the
 * old bytes said. Port_Swap.c and os.c do both. */
void Port_InvalidateDisplayLists(const void *p, u32 size);

/* Graphics settings (gfx_settings.c), edited by the Options screen's
 * "Graphics" menu (src/game/Port_Menu.c) through these code variables
 * (GameSettings_Get/SetCodeVariable). */
#define PORT_CODEVAR_RESOLUTION 0x1000   /* index into the mode list */
#define PORT_CODEVAR_DISPLAY 0x1001      /* 0 windowed, 1 fullscreen */
#define PORT_CODEVAR_VSYNC 0x1002        /* 0 off, 1 on: wait for the display */
#define PORT_CODEVAR_MAXFPS 0x1003       /* index into the frame rate choices */
#define PORT_CODEVAR_GAMMA 0x1004       /* 0 .. 100, a volume-style bar: 50 leaves the picture alone */
#define PORT_CODEVAR_FOV 0x1005         /* 0 .. 100, a volume-style bar: 50 is the game's own view */
#define PORT_IS_CODEVAR(id) ((id) >= PORT_CODEVAR_RESOLUTION && (id) <= PORT_CODEVAR_FOV)
/* Options' "Handling" row (Port_Menu.c): 0 the cars' own, 1 the PC's third mode
 * (GeneralGameSettings audio.handling 2; in the save, unlike the above). */
#define PORT_CODEVAR_HANDLING 0x1010
/* The Battle Options' Weapons screen (Port_Menu.c, Port_BattleItems.c):
 * row `arg`'s weapon on the page shown, 0 on, 1 off; and the page. */
#define PORT_CODEVAR_BATFIL 0x1011
#define PORT_CODEVAR_BATFIL_PAGE 0x1012
/* The content registry's (src/game/Port_Content.h): code variable 0x65 (a
 * track's unlock) for the entry a world select of progression P numbers
 * `arg`: PORT_CODEVAR_TRACK + P. The selects number a mode's tracks in a
 * row (its family's, then the registered ones), the registry anywhere. */
#define PORT_CODEVAR_TRACK 0x1100
#define PORT_IS_TRACK_CODEVAR(id) ((id) >= PORT_CODEVAR_TRACK && (id) < PORT_CODEVAR_TRACK + 0x100)
/* The Gamma and FOV rows reuse the volume rows' bar: an object role that stretches
 * the bar by the code variable (roles 102/103 are the volumes), and an event type
 * that adds the event's delta to the code variable named by its id, clamped to
 * 0 .. 100 (types 0x16/0x17 are the volumes). See InterfaceManager.c. */
#define PORT_ROLE_GAMMA_BAR 105
#define PORT_ROLE_FOV_BAR 106
#define PORT_EVENT_SLIDER 0x40
#define PORT_MAX_CHOICES 10              /* the widest of those choice lists */
u32 Port_GfxGet(s32 id);
void Port_GfxSet(s32 id, u32 value);
void Port_GfxMenuOpened(void);
u32 Port_GfxModeCount(void);
const char *Port_GfxModeName(u32 i);
/* The choice lists of the other rows, VSync and Max FPS: how many options
 * there are, and each one's name. The option's index is what the row's code
 * variable holds, so only this side knows the rates behind the names. */
u32 Port_GfxOptionCount(s32 id);
const char *Port_GfxOptionName(s32 id, u32 i);
void Port_GfxApply(void);
/* What the FOV row multiplies the player's camera by (CameraManager.c). */
f32 Port_GfxFovScale(void);
void Port_Fatal(const char *fmt, ...) PORT_PRINTF(1, 2) __attribute__((noreturn));
#define PORT_TODO(what) Port_Todo(__func__, what)
void Port_Todo(const char *func, const char *what);

/* Streamed music (musicstream.c): a mod's recorded song in place of a
 * sequenced one. SetPack names the pack whose song CreateMusic is about to
 * make (NULL after); Create is 1 when a mod streams that song, and then the
 * game's music hooks are the other four. Refill and Mix run on the AX thread. */
void PortStream_SetPack(const char *name, unsigned type, unsigned id);
int PortStream_Create(void);
s32 PortStream_Destroy(void);
s32 PortStream_SetState(s32 state);
s32 PortStream_SetVol(void);
void PortStream_Refill(void);
void PortStream_Mix(float *out, int n);

#ifdef __cplusplus
}
#endif

#endif /* PORT_H */
