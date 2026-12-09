/* Graphics settings: the Options screen's "Graphics" menu (Port_Menu.c in
 * src/game) edits these through two code variables, and they are kept in
 * <pref>/graphics.cfg next to the memory card files.
 *
 * - Resolution: one of the display's fullscreen modes (SDL), or the
 *   current window size if it isn't one of them. Windowed it sets the window
 *   size, fullscreen the display mode. Any shape works: the renderer follows
 *   the window (gx_draw.c).
 * - Display: windowed or fullscreen.
 * - VSync: whether showing a frame waits for the display to have finished
 *   with the one before it. Off costs no game speed: the retrace pacing below
 *   still sets the rate, only the wait for the display goes.
 * - Max FPS: how many frames a second reach the display. The game asks for one
 *   video retrace per frame of its own work (VIWaitForRetrace), so this is also
 *   the rate the game runs at. Any choice keeps the game's real-world speed:
 *   30 doubles each frame's delta and 120 halves it, and most of the game
 *   integrates its motion from that delta (g_fDeltaTimeMS/g_fDeltaTimeSec, the
 *   ms key tracks). A rate the drawing cannot fit in the shorter frame budget
 *   lands below the choice rather than stuttering (vi.c). "Unlimited" drops
 *   the preset pacing: frames cost only what drawing costs, up to the delta's
 *   own 1 ms floor in TimeHandler, which bounds the rate near 1000 FPS; below
 *   that floor the game's clock would run fast and menu and brief animation
 *   with it, so the pacing holds there.
 * - Gamma: a bar like the volumes', from darker to brighter. The display copy
 *   raises each colour to a power (Port_GfxGammaPower), so it covers everything
 *   on screen, menus and movies too, but not the frames HWVX_DUMP saves.
 * - FOV: a bar like the volumes', -25% to +25% of the view of the camera the
 *   player is driving with (Port_GfxFovScale). Scripted shots keep their framing.
 * - PC textures (graphics.cfg only, no menu row yet): the colours the PC
 *   release's textures are drawn with, the GameCube's (default) or the PC's
 *   own, brighter ones (Port_PCTexturesLookGC).
 * - Movies (graphics.cfg "movies=on|off", no menu row; HWVX_NO_MOVIE
 *   overrides): off skips the intro and ending movies, like the PC release's
 *   Disable Movies option (thp.c MoviesOff).
 * - Split-screen LOD (graphics.cfg "splitlod=full|gc", no menu row): full
 *   detail in split screen (default, like the PC release), or one LOD level
 *   coarser as the GameCube drew it (Port_SplitScreenCoarseLOD).
 * - Main menu (graphics.cfg "mainmenu=original|port", no menu row: the
 *   Graphics screen stays as it is; HWVX_ORIGINAL_MAINMENU=1 or 0 overrides
 *   it): "port" (default) adds the port's rows to the GameCube main menu -
 *   Quit Game, and Multi-Player leading to Online / Local; "original" leaves
 *   the main menu exactly as the release has it, rows, spacing and up/down
 *   ring (Port_OriginalMainMenu, Port_Menu.c). The port's other menu changes
 *   (Graphics in Options, the memory card screens) stay either way. The
 *   GameCube's own main menu has no way to quit: close the window (or Alt+F4,
 *   Cmd+Q) instead. The PC release's main menu has its own Exit to Desktop
 *   and gets no port rows, so this changes nothing there.
 * - Mouse steering (graphics.cfg "mousesteer=on|off", default off, a row on
 *   the launcher's Settings page; HWVX_MOUSESTEER=1 or 0 overrides): the PC
 *   release's mouse controls in races (pad.c, Port_Keyboard.c).
 * - Substep budget (graphics.cfg "substeps=on|off", default off, a row on the launcher's Settings
 *   page; HWVX_SUBSTEPS=1 or 0 overrides, and a round with more than PORT_PHYSICS_GUARD_CARS cars
 *   implies it whatever the row says): the release moves the world in substeps, one contact per
 *   substep, and caps a frame at 102 across every thing - one car wedged out of bounds spends
 *   them and freezes every other car for the rest of the frame. On, each thing gets its own 12
 *   and the frame's cap becomes 12 times the things that move (game/ThingManager.c,
 *   Port_SubstepBudgetOn; HWVX-SDL/docs-pending/battle-car-ceiling.md measured the freeze).
 * - Fall guard (graphics.cfg "fallfix=on|off", default off, a row on the launcher's Settings
 *   page; HWVX_FALLFIX=1 or 0 overrides, and the same car-count rule as the substep budget): on, a
 *   car that has left the world - below its terrain
 *   or 10,000 units out - is put back on its start tile. The release recovers such a car only
 *   where the level's data has a kill plane, a Teleporter with flag bit 4; worlds from
 *   Underworld to five of the Battle arenas have none, and there the car falls for the rest of
 *   the round (game/Port_FallGuard.c, Port_FallFixOn).
 * - Draw distance (graphics.cfg "drawdist=normal|far|all", default normal, a
 *   row on the launcher's Settings page; HWVX_DRAWDIST overrides): Far also
 *   draws the quadrants two steps from each camera's, All every quadrant,
 *   with the far clipping plane and fog pushed out (src/game/Port_DrawDist.c).
 *   Drawing only: the game's own streaming, and so everything it spawns,
 *   stays as it was. Normal in the attract demo, playback and online play.
 * - Stereo (graphics.cfg "stereo=gc|pc", default gc, a row on the launcher's
 *   Settings page; --pc-pan or HWVX_PC_PAN=1 or 0 overrides, main_sdl.c
 *   Port_PCPan): pc pans sounds with the PC release's DirectSound law, far
 *   wider than the GameCube/PS2 equal-power table (game/Voice_.c PCPan).
 * - Renderer (graphics.cfg "renderer=auto|opengl|vulkan|metal|d3d12", default
 *   auto, a row on the launcher's Settings page listing what this machine has;
 *   --renderer NAME or HWVX_RENDERER=NAME wins for one run, main_sdl.c): one
 *   that fails to start falls back to auto, then to OpenGL.
 * - Resolution scale (graphics.cfg "resscale=0.5|0.75|1|1.5|2", default 1, a row
 *   on the launcher's Settings page, Display; --res-scale or HWVX_RESSCALE
 *   overrides, main_sdl.c Port_ResScale): the EFB is the window times this
 *   (gx_draw.c), shown filtered to the window: below 1x for weak GPUs, above
 *   1x as supersampling. "resfilter=nearest" (no row; HWVX_RESFILTER) shows a
 *   scale under 1x with nearest-neighbour pixels instead of bilinear.
 * - Button prompts (graphics.cfg "prompts=auto|original|xbox|ps|switch|keyboard",
 *   default auto, a row in the launcher's Controls; --prompts NAME or HWVX_PROMPTS=NAME
 *   wins for one run; pad.c Port_PromptStyle, game/Port_Prompts.c).
 *
 * The menu changes pending values; Port_GfxApply applies them when the menu
 * closes, so stepping through modes doesn't switch the display each time. The
 * two bars take effect at once, to judge them by, and are saved with the rest. */
#include "port_internal.h"
#include "Port_Mix.h"

/* The renderers (--renderer NAME, graphics.cfg "renderer="), indexed by
 * PORT_RENDERER_* (port_internal.h): the SDL_GPU driver each asks for (main_sdl.c
 * opens it; OpenGL none). */
static const struct {
    const char *name, *title;
    const char *gpuDriver;
} s_renderers[PORT_RENDERER_COUNT] = {
    { "auto", "Auto", NULL },
    { "opengl", "OpenGL", NULL },
    { "vulkan", "Vulkan", "vulkan" },
    { "metal", "Metal", "metal" },
    { "d3d12", "Direct3D 12", "direct3d12" },
};

/* Auto (no --renderer, graphics.cfg's renderer=auto): each platform's native
 * API through SDL_GPU, Direct3D 12 on Windows, Metal on macOS, Vulkan
 * elsewhere; one that fails to start falls back to OpenGL (main), except on
 * Android, which has no desktop OpenGL. A build can pick another (CMake
 * HWVX_DEFAULT_RENDERER). */
#if defined(SDL_PLATFORM_ANDROID)
static const char *const s_defaultRenderer = "vulkan";
#elif defined(HWVX_DEFAULT_RENDERER)
static const char *const s_defaultRenderer = HWVX_DEFAULT_RENDERER;
#elif defined(SDL_PLATFORM_WINDOWS)
static const char *const s_defaultRenderer = "d3d12";
#elif defined(SDL_PLATFORM_APPLE)
static const char *const s_defaultRenderer = "metal";
#else
static const char *const s_defaultRenderer = "vulkan";
#endif

const char *Port_RendererName(int r) {
    return r >= 0 && r < PORT_RENDERER_COUNT ? s_renderers[r].name : NULL;
}

const char *Port_RendererTitle(int r) {
    return r >= 0 && r < PORT_RENDERER_COUNT ? s_renderers[r].title : NULL;
}

int Port_RendererByName(const char *name) {
    int i;

    for (i = 0; i < PORT_RENDERER_COUNT; i++) {
        if (SDL_strcasecmp(name, s_renderers[i].name) == 0) {
            return i;
        }
    }
    return -1;
}

const char *Port_RendererGPUDriver(int r) {
    return r >= 0 && r < PORT_RENDERER_COUNT ? s_renderers[r].gpuDriver : NULL;
}

int Port_RendererDefault(void) {
    int r = Port_RendererByName(s_defaultRenderer);

    return r > PORT_RENDERER_AUTO ? r : PORT_RENDERER_OPENGL;
}

/* OpenGL 3.3 core can start here: a hidden window and context made and
 * dropped (some Windows drivers and Wine have none). Asked once. */
static int OpenGLAvailable(void) {
    static int known = -1;
    SDL_Window *w;

    if (known >= 0) {
        return known;
    }
    known = 0;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    w = SDL_CreateWindow("", 16, 16, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (w != NULL) {
        SDL_GLContext ctx = SDL_GL_CreateContext(w);

        if (ctx != NULL) {
            known = 1;
            SDL_GL_DestroyContext(ctx);
        }
        SDL_DestroyWindow(w);
    }
    return known;
}

int Port_RendererAvailable(int r) {
    int i, n;

    if (r <= PORT_RENDERER_AUTO || r >= PORT_RENDERER_COUNT) {
        return r == PORT_RENDERER_AUTO;
    }
    if (s_renderers[r].gpuDriver == NULL) {
#ifdef SDL_PLATFORM_ANDROID
        return 0;
#else
        return OpenGLAvailable();
#endif
    }
    for (i = 0, n = SDL_GetNumGPUDrivers(); i < n; i++) {
        if (SDL_strcmp(SDL_GetGPUDriver(i), s_renderers[r].gpuDriver) == 0) {
            /* asks the driver for a device it could create, and drops it */
            return SDL_GPUSupportsShaderFormats(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL |
                                                    SDL_GPU_SHADERFORMAT_DXIL,
                                                s_renderers[r].gpuDriver);
        }
    }
    return 0;
}


#define MAX_MODES 48

typedef struct Res {
    int w, h;
} Res;

static Res s_modes[MAX_MODES];
static char s_names[MAX_MODES][16];
static u32 s_numModes;
static u32 s_pendingRes, s_pendingFull, s_pendingVSync, s_pendingFps;

/* The Max FPS row's choices, in menu order. The row's code variable is the
 * index; the rate behind it is the port's business, not the menu's.
 * 0 means unlimited: no retrace pacing, frames go as fast as they draw. */
static const int s_fpsValues[] = { 30, 60, 90, 120, 144, 240, 300, 360, 480, 0 };
#define NUM_FPS ((int)(sizeof(s_fpsValues) / sizeof(s_fpsValues[0])))
static char s_fpsNames[NUM_FPS][16];

/* What VIWaitForRetrace should pace a frame at, from the Max FPS choice. The
 * game runs one logic frame per video retrace and integrates its motion from
 * the frame delta, so any rate keeps the game's speed; the floor is just the
 * slowest choice the menu has. The ceiling is the game's own delta floor:
 * TimeHandler cannot report under 1 ms, so a shorter retrace than that makes
 * the delta a lie and everything it drives runs fast. The unlimited choice
 * comes here as 1000 rather than pacing not at all, and an off-menu rate
 * beyond 1000 is held to it for the same reason. */
int Port_GfxFrameRate(void) {
    if (g_port.maxFps == 0 || g_port.maxFps > 1000) {
        return 1000;
    }
    return g_port.maxFps < 30 ? 30 : g_port.maxFps;
}

#define BAR_MIDDLE 50

/* Half a bar is one doubling of the power: 2 at the dark end, 1/2 at the bright. */
f32 Port_GfxGammaPower(void) {
    return g_port.gamma == BAR_MIDDLE ? 1.0f : SDL_powf(2.0f, (f32)(BAR_MIDDLE - g_port.gamma) / BAR_MIDDLE);
}

/* The PC release's textures (port.h): GameCube colours unless graphics.cfg
 * or HWVX_PC_TEXTURES=pc says the PC's own. Read as each texture decodes. */
/* An environment override, read once: -1 if unset, else whether it equals
 * `on`. These are asked per texture level and per model drawn. */
static int EnvIs(int *cache, const char *name, const char *on) {
    if (*cache == -2) {
        const char *env = SDL_getenv(name);

        *cache = env == NULL ? -1 : SDL_strcmp(env, on) == 0;
    }
    return *cache;
}

int Port_PCTexturesLookGC(void) {
    static int env = -2;
    int pc = EnvIs(&env, "HWVX_PC_TEXTURES", "pc");

    if (Port_MixActive()) {
        /* a mixed build is made for one look: its PC and PS2 texels must
         * agree with its GameCube ones (mix.c, the recipe's "look") */
        return Port_MixLookGC();
    }
    return pc >= 0 ? !pc : !g_port.pcTexturesPC;
}

/* The main menu without the port's rows: graphics.cfg, or HWVX_ORIGINAL_MAINMENU
 * (1: original, 0: the port's). Read each time the main menu is created. */
int Port_OriginalMainMenu(void) {
    const char *env = SDL_getenv("HWVX_ORIGINAL_MAINMENU");

    if (env != NULL) {
        return SDL_atoi(env) != 0;
    }
    return g_port.originalMainMenu;
}

/* Split-screen LOD (graphics.cfg "splitlod=full|gc", no menu row;
 * HWVX_SPLITSCREEN_LOD overrides): the GameCube drew every model one level
 * coarser whenever the screen was split; the PC release does that only at
 * low Geometry Quality. Default: full detail. */
int Port_SplitScreenCoarseLOD(void) {
    static int env = -2;
    int gc = EnvIs(&env, "HWVX_SPLITSCREEN_LOD", "gc");

    return gc >= 0 ? gc : g_port.splitLodGC;
}

/* How many cars the round that is running has: the game says it as it starts the round
 * (State_GamePlay.c). Above PORT_PHYSICS_GUARD_CARS the two guards below are on whatever the
 * Settings row says, because that many cars in one arena is past what the release can put there
 * and its own physics does not hold up - port.h, and docs-pending/battle-car-ceiling.md for the
 * measurement of what it does instead. */
static u32 s_roundCars;

void Port_SetRoundCars(u32 cars) {
    s_roundCars = cars;
}

u32 Port_RoundCars(void) {
    return s_roundCars;
}

static int PhysicsGuardsImplied(void) {
    return s_roundCars > PORT_PHYSICS_GUARD_CARS;
}

int Port_PhysicsGuardsImplied(void) {
    return PhysicsGuardsImplied();
}

/* The per-car substep budget (graphics.cfg "substeps=on|off" and the launcher's Settings;
 * HWVX_SUBSTEPS=1|0 wins over the row and over the car count, for one run): on, each thing settles
 * its own 12 contacts a frame instead of every thing sharing the release's 102 - see
 * Port_SubstepBudgetOn in port.h and docs-pending/battle-car-ceiling.md for the freeze it fixes.
 * Read once a round: the collision code must not change part way through a race. */
int Port_SubstepBudgetOn(void) {
    static int env = -2;

    if (env == -2) {
        const char *e = SDL_getenv("HWVX_SUBSTEPS");

        env = e != NULL ? SDL_atoi(e) != 0 : -1;
    }
    return env >= 0 ? env : (g_port.substepBudget || PhysicsGuardsImplied());
}

/* The out-of-world guard (graphics.cfg "fallfix=on|off" and the launcher's Settings, and the same
 * car-count rule; HWVX_FALLFIX=1|0 wins over both, for one run): on, a car that has left the
 * world is put back on its start tile - game/Port_FallGuard.c does it, and Port_FallGuard.h says
 * why the release cannot. Read each frame: it is a per-frame test, not physics state. */
int Port_FallFixOn(void) {
    static int env = -2;

    if (env == -2) {
        const char *e = SDL_getenv("HWVX_FALLFIX");

        env = e != NULL ? SDL_atoi(e) != 0 : -1;
    }
    return env >= 0 ? env : (g_port.fallFix || PhysicsGuardsImplied());
}

static const char *const s_drawDistNames[3] = { "normal", "far", "all" };

static int DrawDistByName(const char *name) {
    int i;

    for (i = 0; i < 3; i++) {
        if (name != NULL && SDL_strcmp(name, s_drawDistNames[i]) == 0) {
            return i;
        }
    }
    return -1;
}

/* The draw distance (PORT_DRAWDIST_*): HWVX_DRAWDIST, else graphics.cfg. */
int Port_DrawDistSetting(void) {
    static int env = -2;

    if (env == -2) {
        env = DrawDistByName(SDL_getenv("HWVX_DRAWDIST"));
    }
    return env >= 0 ? env : g_port.drawDist;
}

f32 Port_GfxFovScale(void) {
    return 1.0f + 0.25f * (f32)(g_port.fov - BAR_MIDDLE) / BAR_MIDDLE;
}

/* Whether showing a frame should wait for the display to finish with the one
 * before it. The measurement knob wins over the setting. */
int Port_VSyncWanted(void) {
    static int noVSync = -1;

    if (noVSync < 0) {
        const char *e = SDL_getenv("HWVX_NO_VSYNC");

        noVSync = e != NULL && *e == '1';
    }
    return !noVSync && g_port.vsync;
}

/* Which choice a rate is; anything unknown starts at 60. */
static u32 FpsIndex(int rate) {
    int i;

    for (i = 0; i < NUM_FPS; i++) {
        if (s_fpsValues[i] == rate) {
            return (u32)i;
        }
    }
    for (i = 0; i < NUM_FPS; i++) {
        if (s_fpsValues[i] == 60) {
            return (u32)i;
        }
    }
    return 0;
}

static const char *const *FpsNames(void) {
    static const char *names[NUM_FPS];
    static int done;
    int i;

    if (!done) {
        for (i = 0; i < NUM_FPS; i++) {
            if (s_fpsValues[i] == 0) {
                SDL_snprintf(s_fpsNames[i], sizeof(s_fpsNames[i]), "Unlimited");
            } else {
                SDL_snprintf(s_fpsNames[i], sizeof(s_fpsNames[i]), "%d FPS", s_fpsValues[i]);
            }
            names[i] = s_fpsNames[i];
        }
        done = 1;
    }
    return names;
}

static char *ConfigPath(void) {
    char *pref = Port_PrefPath();
    char *path = NULL;

    if (pref != NULL) {
        SDL_asprintf(&path, "%sgraphics.cfg", pref);
        SDL_free(pref);
    }
    return path;
}

/* Fills in what the command line left unset (main_sdl.c, before the window). */
void Port_GfxLoadConfig(int haveSize, int haveFullscreen, int haveVSync, int haveFps) {
    char *path = ConfigPath(), *text, *line, *save;
    int w, h, f, v, fps, bar;

    if (path == NULL) {
        return;
    }
    text = SDL_LoadFile(path, NULL);
    SDL_free(path);
    if (text == NULL) {
        return;
    }
    for (line = SDL_strtok_r(text, "\r\n", &save); line != NULL; line = SDL_strtok_r(NULL, "\r\n", &save)) {
        if (SDL_sscanf(line, "resolution=%dx%d", &w, &h) == 2 && w > 0 && h > 0 && !haveSize) {
            g_port.winW = w;
            g_port.winH = h;
        } else if (SDL_sscanf(line, "fullscreen=%d", &f) == 1 && !haveFullscreen) {
            g_port.fullscreen = f != 0;
        } else if (SDL_sscanf(line, "vsync=%d", &v) == 1 && (v == 0 || v == 1) && !haveVSync) {
            g_port.vsync = v;
        } else if (SDL_sscanf(line, "fps=%d", &fps) == 1 && (fps >= 30 || fps == 0) && !haveFps) {
            g_port.maxFps = fps;
        } else if (SDL_sscanf(line, "gamma=%d", &bar) == 1 && bar >= 0 && bar <= 100) {
            g_port.gamma = bar;
        } else if (SDL_sscanf(line, "fov=%d", &bar) == 1 && bar >= 0 && bar <= 100) {
            g_port.fov = bar;
        } else if (SDL_strcmp(line, "pctextures=pc") == 0) {
            g_port.pcTexturesPC = 1;
        } else if (SDL_strcmp(line, "pctextures=gc") == 0) {
            g_port.pcTexturesPC = 0;
        } else if (SDL_strcmp(line, "mainmenu=original") == 0) {
            g_port.originalMainMenu = 1;
        } else if (SDL_strcmp(line, "mainmenu=port") == 0) {
            g_port.originalMainMenu = 0;
        } else if (SDL_strcmp(line, "movies=off") == 0) {
            g_port.moviesOff = 1;
        } else if (SDL_strcmp(line, "movies=on") == 0) {
            g_port.moviesOff = 0;
        } else if (SDL_strcmp(line, "splitlod=gc") == 0) {
            g_port.splitLodGC = 1;
        } else if (SDL_strcmp(line, "splitlod=full") == 0) {
            g_port.splitLodGC = 0;
        } else if (SDL_strcmp(line, "mousesteer=on") == 0) {
            g_port.mouseSteer = 1;
        } else if (SDL_strcmp(line, "mousesteer=off") == 0) {
            g_port.mouseSteer = 0;
        } else if (SDL_strcmp(line, "substeps=on") == 0) {
            g_port.substepBudget = 1;
        } else if (SDL_strcmp(line, "substeps=off") == 0) {
            g_port.substepBudget = 0;
        } else if (SDL_strcmp(line, "fallfix=on") == 0) {
            g_port.fallFix = 1;
        } else if (SDL_strcmp(line, "fallfix=off") == 0) {
            g_port.fallFix = 0;
        } else if (SDL_strncmp(line, "drawdist=", 9) == 0 && DrawDistByName(line + 9) >= 0) {
            g_port.drawDist = DrawDistByName(line + 9);
        } else if (SDL_strcmp(line, "stereo=pc") == 0) {
            g_port.pcPan = 1;
        } else if (SDL_strcmp(line, "stereo=gc") == 0) {
            g_port.pcPan = 0;
        } else if (SDL_strncmp(line, "prompts=", 8) == 0) {
            int p = Port_PromptsByName(line + 8);

            g_port.prompts = p < 0 ? PORT_PROMPTS_AUTO : p;
        } else if (SDL_strncmp(line, "renderer=", 9) == 0) {
            int r = Port_RendererByName(line + 9);

            if (r < 0) {
                Port_Log("graphics.cfg: renderer=%s is not one of the port's: auto instead", line + 9);
            }
            g_port.renderer = r < 0 ? PORT_RENDERER_AUTO : r;
        } else if (SDL_strncmp(line, "resscale=", 9) == 0) {
            int i;

            for (i = 0; i < PORT_RESSCALE_COUNT; i++) {
                if (SDL_strcmp(line + 9, g_portResScaleNames[i]) == 0) {
                    g_port.resScale = i;
                }
            }
        } else if (SDL_strcmp(line, "resfilter=nearest") == 0) {
            g_port.resNearest = 1;
        } else if (SDL_strcmp(line, "resfilter=linear") == 0) {
            g_port.resNearest = 0;
        }
    }
    SDL_free(text);
}

static void SaveConfig(int w, int h, int full) {
    char *path = ConfigPath(), buf[480];
    int n;

    if (path == NULL) {
        return;
    }
    /* no resolution yet (the launcher saving before any window): none written */
    n = w > 0 && h > 0 ? SDL_snprintf(buf, sizeof(buf), "resolution=%dx%d\n", w, h) : 0;
    n += SDL_snprintf(buf + n, sizeof(buf) - (size_t)n,
                     "fullscreen=%d\nvsync=%d\nfps=%d\ngamma=%d\nfov=%d\npctextures=%s\n"
                     "mainmenu=%s\nsplitlod=%s\nmovies=%s\nmousesteer=%s\nsubsteps=%s\nfallfix=%s\n"
                     "drawdist=%s\nstereo=%s\nrenderer=%s\n"
                     "resscale=%s\nresfilter=%s\nprompts=%s\n",
                     full, g_port.vsync, g_port.maxFps, g_port.gamma, g_port.fov,
                     g_port.pcTexturesPC ? "pc" : "gc", g_port.originalMainMenu ? "original" : "port",
                     g_port.splitLodGC ? "gc" : "full", g_port.moviesOff ? "off" : "on",
                     g_port.mouseSteer ? "on" : "off",
                     g_port.substepBudget ? "on" : "off",
                     g_port.fallFix ? "on" : "off",
                     s_drawDistNames[g_port.drawDist >= 0 && g_port.drawDist < 3 ? g_port.drawDist : 0],
                     g_port.pcPan ? "pc" : "gc",
                     Port_RendererName(g_port.renderer) != NULL ? Port_RendererName(g_port.renderer) : "auto",
                     g_portResScaleNames[g_port.resScale >= 0 && g_port.resScale < PORT_RESSCALE_COUNT
                                             ? g_port.resScale : PORT_RESSCALE_DEFAULT],
                     g_port.resNearest ? "nearest" : "linear",
                     Port_PromptsName(g_port.prompts));
    if (!SDL_SaveFile(path, buf, (size_t)n)) {
        Port_Log("graphics.cfg: %s", SDL_GetError());
    }
    SDL_free(path);
}

/* The launcher's Settings page (launcher.c): the settings as they are in
 * g_port, before the game's window exists. */
void Port_GfxSaveConfig(void) {
    SaveConfig(g_port.winW, g_port.winH, g_port.fullscreen);
}

static SDL_DisplayID Display(void) {
    SDL_DisplayID d = SDL_GetDisplayForWindow(g_port.window);
    return d != 0 ? d : SDL_GetPrimaryDisplay();
}

/* The resolution in use: the fullscreen mode, or the window size. */
static Res Current(void) {
    Res r = { 640, 480 };

    if (SDL_GetWindowFlags(g_port.window) & SDL_WINDOW_FULLSCREEN) {
        const SDL_DisplayMode *m = SDL_GetWindowFullscreenMode(g_port.window);
        if (m == NULL) {
            m = SDL_GetDesktopDisplayMode(Display());
        }
        if (m != NULL) {
            r.w = m->w;
            r.h = m->h;
        }
    } else {
        SDL_GetWindowSize(g_port.window, &r.w, &r.h);
    }
    return r;
}

static void AddMode(int w, int h) {
    u32 i;

    for (i = 0; i < s_numModes; i++) {
        if (s_modes[i].w == w && s_modes[i].h == h) {
            return;
        }
    }
    if (s_numModes < MAX_MODES) {
        s_modes[s_numModes].w = w;
        s_modes[s_numModes].h = h;
        s_numModes++;
    }
}

static int CompareRes(const void *a, const void *b) {
    const Res *x = a, *y = b;
    if (x->w != y->w) return y->w - x->w;
    return y->h - x->h;
}

/* The menu opens: list the display's modes (largest first) and start from
 * the settings in use. */
void Port_GfxMenuOpened(void) {
    SDL_DisplayMode **modes;
    Res cur = Current();
    int count = 0, i;

    s_numModes = 0;
    modes = SDL_GetFullscreenDisplayModes(Display(), &count);
    for (i = 0; modes != NULL && i < count; i++) {
        AddMode(modes[i]->w, modes[i]->h);
    }
    SDL_free(modes);
    AddMode(cur.w, cur.h);
    SDL_qsort(s_modes, s_numModes, sizeof(Res), CompareRes);
    s_pendingRes = 0;
    for (i = 0; i < (int)s_numModes; i++) {
        SDL_snprintf(s_names[i], sizeof(s_names[i]), "%dx%d", s_modes[i].w, s_modes[i].h);
        if (s_modes[i].w == cur.w && s_modes[i].h == cur.h) {
            s_pendingRes = (u32)i;
        }
    }
    s_pendingFull = (SDL_GetWindowFlags(g_port.window) & SDL_WINDOW_FULLSCREEN) != 0;
    s_pendingVSync = g_port.vsync != 0;
    s_pendingFps = FpsIndex(g_port.maxFps);
}

u32 Port_GfxModeCount(void) {
    return s_numModes;
}

const char *Port_GfxModeName(u32 i) {
    return i < s_numModes ? s_names[i] : "";
}

u32 Port_GfxGet(s32 id) {
    switch (id) {
    case PORT_CODEVAR_RESOLUTION: return s_pendingRes;
    case PORT_CODEVAR_DISPLAY: return s_pendingFull;
    case PORT_CODEVAR_VSYNC: return s_pendingVSync;
    case PORT_CODEVAR_MAXFPS: return s_pendingFps;
    case PORT_CODEVAR_GAMMA: return (u32)g_port.gamma;
    case PORT_CODEVAR_FOV: return (u32)g_port.fov;
    }
    return 0;
}

void Port_GfxSet(s32 id, u32 value) {
    switch (id) {
    case PORT_CODEVAR_RESOLUTION:
        if (value < s_numModes) {
            s_pendingRes = value;
        }
        break;
    case PORT_CODEVAR_DISPLAY:
        s_pendingFull = value != 0;
        break;
    case PORT_CODEVAR_VSYNC:
        s_pendingVSync = value != 0;
        break;
    case PORT_CODEVAR_MAXFPS:
        if (value < NUM_FPS) {
            s_pendingFps = value;
        }
        break;
    case PORT_CODEVAR_GAMMA:
        g_port.gamma = value > 100 ? 100 : (int)value;
        break;
    case PORT_CODEVAR_FOV:
        g_port.fov = value > 100 ? 100 : (int)value;
        break;
    }
}

/* The other two rows' choice lists, for the menu to show. */
u32 Port_GfxOptionCount(s32 id) {
    switch (id) {
    case PORT_CODEVAR_VSYNC: return 2;
    case PORT_CODEVAR_MAXFPS: return NUM_FPS;
    }
    return 0;
}

const char *Port_GfxOptionName(s32 id, u32 i) {
    static const char *const vsyncNames[2] = { "Off", "On" };

    switch (id) {
    case PORT_CODEVAR_VSYNC: return i < 2 ? vsyncNames[i] : "";
    case PORT_CODEVAR_MAXFPS: return i < NUM_FPS ? FpsNames()[i] : "";
    }
    return "";
}

/* Sets the fullscreen mode closest to w x h (used when the window goes or
 * starts fullscreen). */
void Port_GfxSetFullscreenMode(int w, int h) {
    SDL_DisplayMode mode;

    if (SDL_GetClosestFullscreenDisplayMode(Display(), w, h, 0.0f, true, &mode)) {
        SDL_SetWindowFullscreenMode(g_port.window, &mode);
    }
}

/* The menu closes: apply what changed and save it. */
void Port_GfxApply(void) {
    Res cur = Current(), r;
    int full = (SDL_GetWindowFlags(g_port.window) & SDL_WINDOW_FULLSCREEN) != 0;
    int rate;

    if (s_pendingFps >= NUM_FPS) {
        s_pendingFps = FpsIndex(60);
    }
    rate = s_fpsValues[s_pendingFps];

    /* VSync and the frame rate cost no display mode change, so they are dealt
     * with before the mode is compared, and saved even if nothing else moved. */
    if ((int)s_pendingVSync != g_port.vsync || rate != g_port.maxFps) {
        if (rate > 0) {
            Port_Log("graphics: vsync %s, max %d FPS", (int)s_pendingVSync ? "on" : "off", rate);
        } else {
            Port_Log("graphics: vsync %s, max unlimited", (int)s_pendingVSync ? "on" : "off");
        }
        g_port.vsync = (int)s_pendingVSync;
        g_port.maxFps = rate;
    }
    if (s_numModes == 0) {
        return;
    }
    r = s_modes[s_pendingRes];
    if (r.w == cur.w && r.h == cur.h && (int)s_pendingFull == full) {
        SaveConfig(r.w, r.h, (int)s_pendingFull);
        return;
    }
    Port_Log("graphics: %dx%d %s", r.w, r.h, s_pendingFull ? "fullscreen" : "windowed");
    if (s_pendingFull) {
        Port_GfxSetFullscreenMode(r.w, r.h);
        SDL_SetWindowFullscreen(g_port.window, true);
    } else {
        SDL_SetWindowFullscreen(g_port.window, false);
        SDL_SetWindowSize(g_port.window, r.w, r.h);
        SDL_SetWindowPosition(g_port.window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    SDL_SyncWindow(g_port.window);
    g_port.fullscreen = (int)s_pendingFull;
    SaveConfig(r.w, r.h, (int)s_pendingFull);
}

const f32 g_portResScales[PORT_RESSCALE_COUNT] = { 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };
const char *const g_portResScaleNames[PORT_RESSCALE_COUNT] = { "0.5", "0.75", "1", "1.5", "2" };

/* The resolution scale (port_internal.h): --res-scale, else HWVX_RESSCALE
 * (main_sdl.c, g_port.resScaleOverride), else graphics.cfg "resscale=". */
f32 Port_ResScale(void) {
    int i = g_port.resScale;

    if (g_port.resScaleOverride > 0.0f) {
        return g_port.resScaleOverride;
    }
    return g_portResScales[i >= 0 && i < PORT_RESSCALE_COUNT ? i : PORT_RESSCALE_DEFAULT];
}

int Port_ResScaleNearest(void) {
    const char *e = SDL_getenv("HWVX_RESFILTER");

    return e != NULL && *e ? SDL_strcmp(e, "nearest") == 0 : g_port.resNearest;
}
