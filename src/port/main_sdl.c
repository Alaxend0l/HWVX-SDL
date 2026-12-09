/* SDL3 entry point. Replaces the GameCube main() and Main_NGC.c: sets up the
 * window, renderer and game arena, then runs the game's Main_Init/Main_Loop. */
#include "viewer.h"
#include "gx_render.h"
#include "disc.h"
#include "Port_Mix.h"
#include "xdl.h"
#include "../game/include/Port_Convert.h"
#include "../game/include/Port_Mods.h"

#include <SDL3/SDL_main.h>
#include <stdio.h>

/* Globals that main()/Main_NGC.c owned on the GameCube. */
s64 g_resetTicks;
s32 shithack;
s32 m_ilpreset_803C7620;
s32 m_reset;
s32 m_cd_drive_status;
s8 g_bBlockReset;
s32 g_viewID;
s8 NGC_Thread_On;
u8 Thread[0x310];
u8 ThreadStack[0x5000];
void *g_frameBuffer1;
void *g_frameBuffer2;
void *g_currentBuffer;

/* GXNtsc480IntDf as the original uses it: InitRenderMode (Main_NGC.c) passes
 * it through GXAdjustForOverscan(rmode, rmodeobj, 0, 16), which trims 16
 * lines top and bottom: a 448-line EFB and XFB, shown 16 lines down. The game
 * draws its windows into those 448 lines (Render_.c: 0.93333334 = 448 / 480);
 * GX_DrawCopyDisp stretches them to the window, as the TV's overscan hid the
 * border. Layout of GXRenderModeObj, 0x3C bytes. */
static struct {
    u32 viTVmode;
    u16 fbWidth, efbHeight, xfbHeight;
    u16 viXOrigin, viYOrigin, viWidth, viHeight;
    u32 xFBmode;
    u8 field_rendering, aa;
    u8 sample_pattern[12][2];
    u8 vfilter[7];
} s_renderMode = {
    0, 640, 448, 448, 40, 16, 640, 448, 1, 0, 0,
    { {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6},
      {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6} },
    { 0, 0, 21, 22, 21, 0, 0 },
};
void *rmode = &s_renderMode;

PortState g_port;

/* Renderer r runs (Auto: the platform's default). */
static void UseRenderer(int r) {
    if (r <= PORT_RENDERER_AUTO || r >= PORT_RENDERER_COUNT) {
        r = Port_RendererDefault();
    }
    g_gxr = r == PORT_RENDERER_OPENGL ? &g_gxGL : &g_gxSDLGPU;
    g_port.gpuDriver = Port_RendererGPUDriver(r);
}

/* --renderer NAME or HWVX_RENDERER=NAME: this run's renderer, graphics.cfg's
 * left as it is (-1: none given, graphics.cfg decides). */
static int s_rendererOverride = -1;

/* --vsync on|off, also written 1/0. -1: not something the port takes. */
static int ParseVSync(const char *s) {
    if (SDL_strcasecmp(s, "on") == 0 || SDL_strcasecmp(s, "yes") == 0 || SDL_strcmp(s, "1") == 0) {
        return 1;
    }
    if (SDL_strcasecmp(s, "off") == 0 || SDL_strcasecmp(s, "no") == 0 || SDL_strcmp(s, "0") == 0) {
        return 0;
    }
    return -1;
}

/* A resolution scale ("1.5", "1.5x"), held to 0.5 .. 2; 0 if it isn't one. */
static f32 ParseResScale(const char *s) {
    f32 v = s != NULL ? (f32)SDL_atof(s) : 0.0f;

    return v <= 0.0f ? 0.0f : v < 0.5f ? 0.5f : v > 2.0f ? 2.0f : v;
}

/* --mix / --mix-build (or HWVX_MIX, HWVX_MIX_BUILD): a mixed build's recipe (mix.c). */
static const char *s_mixRecipe;
static int s_mixBuild;
static int s_pcPanOverride = -1;   /* --pc-pan, HWVX_PC_PAN (-1: graphics.cfg decides) */
/* --mix-scan RECIPE: the builder's first pass alone, its list into the cache (Port_Mix.h) */
static int s_mixScan;

static void ParseArgs(int argc, char **argv) {
    int i, v, haveSize = 0, haveVSync = 0, haveFps = 0, haveDisplay = 0;

    g_port.dataDir = NULL;   /* FindDataDir */
    g_port.program = argc > 0 ? argv[0] : NULL;
    /* the hwvx-launcher copy (CMakeLists.txt) opens the launcher, like --launcher */
    if (argc > 0 && argv[0] != NULL) {
        const char *name = argv[0], *sep;

        for (sep = argv[0]; *sep != '\0'; sep++) {
            if (*sep == '/' || *sep == '\\') {
                name = sep + 1;
            }
        }
        g_port.launcher = SDL_strncasecmp(name, "hwvx-launcher", 13) == 0;
    }
    g_port.scale = 2;
    g_port.resetSave = 0;
    g_port.vsync = 1;        /* what the GameCube's own retrace wait does */
    g_port.maxFps = 60;
    g_port.gamma = 50;
    g_port.fov = 50;
    UseRenderer(PORT_RENDERER_AUTO);
    g_port.resScale = PORT_RESSCALE_DEFAULT;
#ifdef SDL_PLATFORM_ANDROID
    g_port.fullscreen = 1;
#endif
    for (i = 1; i < argc; i++) {
        if (SDL_strcmp(argv[i], "--data") == 0 && i + 1 < argc) {
            g_port.dataDir = argv[++i];
        } else if (SDL_strcmp(argv[i], "--scale") == 0 && i + 1 < argc) {
            g_port.scale = SDL_atoi(argv[++i]);
            haveSize = 1;
        } else if (SDL_strcmp(argv[i], "--window") == 0 && i + 1 < argc &&
                   SDL_sscanf(argv[i + 1], "%dx%d", &g_port.winW, &g_port.winH) == 2 &&
                   g_port.winW > 0 && g_port.winH > 0) {
            i++;
            haveSize = 1;
        } else if (SDL_strcmp(argv[i], "--fullscreen") == 0) {
            g_port.fullscreen = 1;
            haveDisplay = 1;
        } else if (SDL_strcmp(argv[i], "--windowed") == 0) {
            g_port.fullscreen = 0;      /* whatever graphics.cfg says */
            haveDisplay = 1;
        } else if (SDL_strcmp(argv[i], "--vsync") == 0 && i + 1 < argc &&
                   (v = ParseVSync(argv[i + 1])) >= 0) {
            g_port.vsync = v;
            haveVSync = 1;
            i++;
        } else if (SDL_strcmp(argv[i], "--fps") == 0 && i + 1 < argc && (v = SDL_atoi(argv[i + 1])) >= 0) {
            g_port.maxFps = v;
            haveFps = 1;
            i++;
        } else if ((SDL_strcmp(argv[i], "--mix") == 0 || SDL_strcmp(argv[i], "--mix-build") == 0) && i + 1 < argc) {
            s_mixBuild = argv[i][5] != 0;
            s_mixRecipe = argv[++i];
        } else if (SDL_strcmp(argv[i], "--mix-scan") == 0 && i + 1 < argc) {
            s_mixScan = 1;      /* internal: Port_MixUiRefsLoad runs it */
            s_mixRecipe = argv[++i];
        } else if (SDL_strcmp(argv[i], "--launcher") == 0) {
            g_port.launcher = 1;
        } else if (SDL_strcmp(argv[i], "--convert-xdl") == 0 && i + 1 < argc) {
            g_port.convertDir = argv[++i];
        } else if (SDL_strcmp(argv[i], "--install-mod") == 0 && i + 1 < argc) {
            char err[256];   /* a .xmod into the mods folder (Port_Mods.c), then exit */

            if (!Port_ModsInstall(argv[++i], err, sizeof(err))) {
                SDL_Log("%s: %s", argv[i], err);
                exit(1);
            }
            exit(0);
        } else if (SDL_strcmp(argv[i], "--show-position") == 0) {
            g_port.showPosition = 1;
        } else if (SDL_strcmp(argv[i], "--reset-save") == 0) {
            g_port.resetSave = 1;
        } else if (SDL_strcmp(argv[i], "--gc-air-camera") == 0) {
            g_port.gcAirCamera = 1;
        } else if (SDL_strcmp(argv[i], "--pc-pan") == 0) {
            s_pcPanOverride = 1;
        } else if (SDL_strcmp(argv[i], "--res-scale") == 0 && i + 1 < argc) {
            g_port.resScaleOverride = ParseResScale(argv[++i]);
        } else if (SDL_strcmp(argv[i], "--renderer") == 0 && i + 1 < argc && Port_RendererByName(argv[i + 1]) >= 0) {
            s_rendererOverride = Port_RendererByName(argv[++i]);
        } else if (SDL_strcmp(argv[i], "--prompts") == 0 && i + 1 < argc && Port_PromptsByName(argv[i + 1]) >= 0) {
            Port_PromptsOverride(Port_PromptsByName(argv[++i]));
        } else {
            SDL_Log("usage: %s [--data DIR] [--scale N] [--window WxH] [--fullscreen|--windowed]", argv[0]);
            SDL_Log("              [--vsync on|off] [--fps N] [--renderer NAME] [--prompts NAME] [--reset-save]");
            SDL_Log("              [--launcher]");
            SDL_Log("              [--gc-air-camera] [--pc-pan] [--res-scale N]");
            SDL_Log("  --data PATH      a GameCube disc image (.iso) or the extracted disc files");
            SDL_Log("                   (default: the one chosen last time, or an .iso or files/");
            SDL_Log("                   next to the program, or orig/files)");
            SDL_Log("  --window WxH     window size, any shape (default: 640x480 times --scale)");
            SDL_Log("  --vsync on|off   whether a frame waits for the display (default: on)");
            SDL_Log("  --fps N          frame rate: 30, 60 (default), 90, 120, 144, 240, 300,");
            SDL_Log("                   360, 480, or 0 for unlimited (the game's 1 ms time");
            SDL_Log("                   floor bounds it near 1000); a rate the drawing");
            SDL_Log("                   cannot reach lands where it fits");
            SDL_Log("  --renderer NAME  auto, opengl, vulkan, metal or d3d12 for this run (default:");
            SDL_Log("                   graphics.cfg renderer=, the launcher's Settings: Renderer, else auto:");
            SDL_Log("                   %s; also HWVX_RENDERER=NAME; one that fails to start", Port_RendererName(Port_RendererDefault()));
            SDL_Log("                   falls back to auto, then to opengl)");
            SDL_Log("  --prompts NAME   button prompts for this run: auto (the device last pressed),");
            SDL_Log("                   original (the release's), xbox, ps, switch or keyboard (default:");
            SDL_Log("                   graphics.cfg prompts=, the launcher's Controls; also HWVX_PROMPTS=NAME)");
            SDL_Log("  --reset-save     start from default game data: the newest save is not loaded");
            SDL_Log("  --gc-air-camera  the GameCube/PS2 orbit camera: a trigger's orbit around");
            SDL_Log("                   an object hands back to the car when it is tipped over");
            SDL_Log("                   (default: the PC's, the orbit runs its course;");
            SDL_Log("                   also HWVX_GC_AIR_CAMERA=1)");
            SDL_Log("  --pc-pan         the PC release's stereo pan: sounds to the side play from");
            SDL_Log("                   one speaker (default: the GameCube/PS2's narrower pan;");
            SDL_Log("                   also HWVX_PC_PAN=1; the launcher's Settings: Stereo)");
            SDL_Log("  --res-scale N    render at N times the window's size, 0.5 to 2 (default 1;");
            SDL_Log("                   also HWVX_RESSCALE; the launcher's Settings: Resolution scale)");
            SDL_Log("  --launcher       open the launcher (game data, releases) instead of booting");
            SDL_Log("  --mix RECIPE     play a mixed build: one game from the releases you imported,");
            SDL_Log("                   by a recipe (\"ultimate\", or a .jsonc file)");
            SDL_Log("  --mix-build RECIPE  convert all of its packs into the cache, then quit");
            SDL_Log("  --convert-xdl DIR  convert every pack of --data PATH to the .xdl cache in DIR");
            SDL_Log("                   and exit (what the launcher's Convert page runs)");
            SDL_Log("  --install-mod FILE  unpack a .xmod package into the mods folder and exit");
            exit(1);
        }
    }
    if (g_port.scale < 1) {
        g_port.scale = 1;
    }
    if (s_mixRecipe == NULL) {
        const char *env = SDL_getenv("HWVX_MIX_BUILD");

        s_mixBuild = env != NULL && *env;
        s_mixRecipe = s_mixBuild ? env : SDL_getenv("HWVX_MIX");
        if (s_mixRecipe != NULL && *s_mixRecipe == 0) {
            s_mixRecipe = NULL;
        }
    }
    if (!g_port.gcAirCamera) {
        const char *env = SDL_getenv("HWVX_GC_AIR_CAMERA");

        g_port.gcAirCamera = env != NULL && SDL_atoi(env) != 0;
    }
    if (s_rendererOverride < 0 && SDL_getenv("HWVX_RENDERER") != NULL && *SDL_getenv("HWVX_RENDERER")) {
        s_rendererOverride = Port_RendererByName(SDL_getenv("HWVX_RENDERER"));
        if (s_rendererOverride < 0) {
            Port_Log("HWVX_RENDERER=%s: no such renderer (auto, opengl, vulkan, metal, d3d12)", SDL_getenv("HWVX_RENDERER"));
        }
    }
    if (s_pcPanOverride < 0 && SDL_getenv("HWVX_PC_PAN") != NULL && *SDL_getenv("HWVX_PC_PAN")) {
        s_pcPanOverride = SDL_atoi(SDL_getenv("HWVX_PC_PAN")) != 0;
    }
    if (g_port.resScaleOverride == 0.0f && SDL_getenv("HWVX_RESSCALE") != NULL) {
        g_port.resScaleOverride = ParseResScale(SDL_getenv("HWVX_RESSCALE"));
    }
    Port_GfxLoadConfig(haveSize, haveDisplay || g_port.fullscreen, haveVSync, haveFps);
}

/* --reset-save: the game side reads the flag through this accessor rather
 * than our private PortState (port_internal.h is not in the game code). */
int Port_ResetSave(void) {
    return g_port.resetSave;
}

/* --gc-air-camera / HWVX_GC_AIR_CAMERA=1, for game/CameraManager.c (port.h). */
int Port_GCAirCamera(void) {
    return g_port.gcAirCamera;
}

/* The stereo pan, for game/Voice_.c (port.h): --pc-pan, else HWVX_PC_PAN=1 or 0,
 * else graphics.cfg "stereo=" (the launcher's Settings page). */
int Port_PCPan(void) {
    return s_pcPanOverride >= 0 ? s_pcPanOverride : g_port.pcPan;
}

/* ---- the game data ----------------------------------------------------- */

#define DATA_MARKER "HW_share.xgc"   /* in the root of the extracted disc */

static int HasData(const char *dir) {
    /* the GameCube's files, or the PC release's install folder (HW_share.xpc),
     * the PS2 disc's files (XPS/ENGLISH/HW_share.xps) or that folder itself
     * (dvd.c DVDOpen); names matched without case, as dvd.c reads them */
    static const char *const markers[] = { DATA_MARKER, "HW_share.xpc", "XPS/ENGLISH/HW_share.xps", "HW_share.xps" };
    size_t i;

    if (dir == NULL || *dir == '\0') {
        return 0;
    }
    for (i = 0; i < SDL_arraysize(markers); i++) {
        char *path = Port_FindNoCase(dir, markers[i]);
        SDL_PathInfo info;
        int is = path != NULL && SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;

        SDL_free(path);
        if (is) {
            return 1;
        }
    }
    return 0;
}

/* Why the last disc image DataIn tried was refused, for the messages. */
static char s_imageError[256];

/* A GameCube disc image with the game's files: opened (disc.c), so the game
 * reads from it. */
static int UseImage(const char *path) {
    SDL_IOStream *io;

    if (!Disc_Open(path)) {
        SDL_snprintf(s_imageError, sizeof(s_imageError), "%s: %s", path, SDL_GetError());
        return 0;
    }
    io = Disc_OpenFile(DATA_MARKER);
    if (io == NULL) {
        SDL_snprintf(s_imageError, sizeof(s_imageError), "%s is a GameCube disc (%s) but not "
                     "Hot Wheels: Velocity X", path, Disc_GameID());
        Disc_Close();
        return 0;
    }
    SDL_CloseIO(io);
    return 1;
}

typedef struct ImageScan {
    const char *dir;
    char *found;
} ImageScan;

static SDL_EnumerationResult SDLCALL ScanImage(void *userdata, const char *dir, const char *name) {
    ImageScan *scan = userdata;
    char *path = NULL;

    if (Disc_IsImageName(name) && SDL_asprintf(&path, "%s%s", dir, name) > 0) {
        if (UseImage(path)) {
            scan->found = path;
            return SDL_ENUM_SUCCESS;
        }
        SDL_free(path);
    }
    return SDL_ENUM_CONTINUE;
}

/* The game data at path, as a new string, or NULL: path itself when it is a
 * disc image (then opened) or a folder of extracted files, a files/ folder in
 * it (what Dolphin's "Extract Entire Disc" makes), or a disc image in it. */
static char *DataIn(const char *dir) {
    char path[1024];
    size_t n;
    SDL_PathInfo info;
    ImageScan scan = { NULL, NULL };

    Disc_Close();
    if (dir == NULL || *dir == '\0') {
        return NULL;
    }
    SDL_strlcpy(path, dir, sizeof(path));
    n = SDL_strlen(path);
    while (n > 1 && (path[n - 1] == '/' || path[n - 1] == '\\')) {
        path[--n] = '\0';
    }
    if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE) {
        return UseImage(path) ? SDL_strdup(path) : NULL;
    }
    if (HasData(path)) {
        return SDL_strdup(path);
    }
    SDL_strlcat(path, "/files", sizeof(path));
    if (HasData(path)) {
        return SDL_strdup(path);
    }
    path[n] = '\0';
    SDL_strlcat(path, "/", sizeof(path));
    SDL_EnumerateDirectory(path, ScanImage, &scan);
    return scan.found;
}

#ifdef SDL_PLATFORM_ANDROID
/* The image or folder found or chosen last time: datadir.txt in the save
 * folder. Android only: on desktop the launcher keeps the choice, and takes
 * over an old datadir.txt on its first run. */
static char *SavedDataPath(void) {
    char *pref = Port_PrefPath();
    char *path = NULL;

    if (pref != NULL) {
        SDL_asprintf(&path, "%sdatadir.txt", pref);
        SDL_free(pref);
    }
    return path;
}

static char *LoadDataDir(void) {
    char *path = SavedDataPath();
    char *dir = path != NULL ? SDL_LoadFile(path, NULL) : NULL;

    SDL_free(path);
    return dir;
}

static void SaveDataDir(const char *dir) {
    char *path = SavedDataPath();

    if (path != NULL && !SDL_SaveFile(path, dir, SDL_strlen(dir))) {
        Port_Log("could not remember the game data folder: %s", SDL_GetError());
    }
    SDL_free(path);
}
#endif

/* Places a packaged game looks without being told. */
static char *SearchDataDir(char *searched, size_t size) {
    const char *base = SDL_GetBasePath();   /* SDL owns it; ends in a separator */
    char *pref = Port_PrefPath();
    char *candidates[12] = { NULL };
    char *found = NULL;
    int i, n = 0;

    /* (DataIn also takes a files/ folder or an .iso in each) */
    if (base != NULL) {
        candidates[n++] = SDL_strdup(base);                      /* next to the program */
        SDL_asprintf(&candidates[n++], "%sorig", base);
#ifdef SDL_PLATFORM_MACOS
        if (SDL_strstr(base, ".app/Contents/") != NULL) {         /* next to the .app (base: Contents/Resources/) */
            SDL_asprintf(&candidates[n++], "%s../../..", base);
        }
#endif
    }
    candidates[n++] = SDL_strdup("orig");                       /* the source tree */
    if (pref != NULL) {
        candidates[n++] = SDL_strdup(pref);
    }
#ifdef SDL_PLATFORM_ANDROID
    if (SDL_GetAndroidExternalStoragePath() != NULL) {
        candidates[n++] = SDL_strdup(SDL_GetAndroidExternalStoragePath());
        SDL_asprintf(&candidates[n++], "%s/files", SDL_GetAndroidExternalStoragePath());
    }
    candidates[n++] = SDL_strdup("/storage/emulated/0/HWVX");    /* needs "All files access" */
#endif
    for (i = 0; i < n; i++) {
        if (found == NULL && candidates[i] != NULL && (found = DataIn(candidates[i])) == NULL) {
            SDL_strlcat(searched, "\n", size);
            SDL_strlcat(searched, candidates[i], size);
        }
        SDL_free(candidates[i]);
    }
    SDL_free(pref);
    return found;
}

/* For the launcher: the usual places, the ones searched noted for errors. */
static char s_searched[2048];

static char *SearchForLauncher(void) {
    return SearchDataDir(s_searched, sizeof(s_searched));
}

/* A mixed build: the releases come from the recipe and sources.cfg (mix.c);
 * the data folder is the one the menus come from, or the GameCube's disc
 * image. --mix-build says what stopped it as the launcher reads it. */
static void MixDataDir(void) {
    char err[512];
    int rel;

    if (!Port_MixSetup(s_mixRecipe, s_mixBuild, DataIn, err, sizeof(err))) {
        if (s_mixBuild) {
            printf("@error %s\n", err);
            fflush(stdout);
        }
        Port_Fatal("Mixed build: %s", err);
    }
    if (s_mixScan) {
        Xdl_SetModes(0, 0);     /* the first pass reads and writes no cache */
    } else {
        /* played: the list of shared interface textures before the first pack (Port_Mix.h) */
        Port_MixUiRefsLoad(g_port.program, s_mixRecipe);
    }
    rel =Disc_IsOpen() ? PORT_DATA_GC : Port_MixCandidate("HW_IPack.xgc", 0);
    if (rel < 0) {
        Port_Fatal("Mixed build: none of the recipe's releases is imported");
    }
    g_port.dataDir = Port_MixRoot(rel);
}

/* Sets g_port.dataDir: --data, else the folder used last time, else the
 * usual places, else (desktop) the player picks it. */
static void FindDataDir(void) {
    char searched[2048] = "";
    char *dir;

    if (s_mixRecipe != NULL) {
        MixDataDir();
        return;
    }
    if (g_port.dataDir != NULL) {   /* --data */
        s_imageError[0] = 0;
        if ((dir = DataIn(g_port.dataDir)) == NULL) {
            if (s_imageError[0] != 0) {
                Port_Fatal("Game data not found.\n\nThe disc image can't be used:\n%s", s_imageError);
            }
            Port_Fatal("Game data not found.\n\nExpected a GameCube disc image (.iso) or the extracted "
                       "disc files (" DATA_MARKER ", worlds_/, audio_/ ...) in:\n%s", g_port.dataDir);
        }
        g_port.dataDir = dir;
        return;
    }
#ifndef SDL_PLATFORM_ANDROID
    /* the launcher (launcher.c): the chosen release, the launcher window when
     * there is none or it was asked for (--launcher), or quit */
    {
        int window = SDL_getenv("HWVX_NO_DIALOG") == NULL;
        char *chosen = Port_Launcher(g_port.launcher, window, DataIn, SearchForLauncher);

        if (Port_LauncherMix() != NULL) {
            /* the Play page's "Mixed game": as --mix RECIPE */
            SDL_free(chosen);
            s_mixRecipe = Port_LauncherMix();
            s_mixBuild = 0;
            MixDataDir();
            return;
        }
        if (chosen == NULL && window) {
            exit(0);
        }
        dir = chosen != NULL ? DataIn(chosen) : NULL;
        SDL_free(chosen);
        SDL_strlcpy(searched, s_searched, sizeof(searched));
    }
#else
    dir = LoadDataDir();
    if (dir != NULL) {
        char *found = DataIn(dir);

        SDL_free(dir);
        dir = found;
    }
    if (dir == NULL) {
        dir = SearchDataDir(searched, sizeof(searched));
    }
#endif
    if (dir == NULL) {
        Port_Fatal("Game data not found.\n\nThe game needs your own GameCube disc: an image of it "
                   "(.iso), or its extracted files (" DATA_MARKER ", worlds_/, audio_/ ... in a files/ "
                   "folder). Put either in one of:%s"
#ifndef SDL_PLATFORM_ANDROID
                   "\n\nor pass the location with --data PATH."
#endif
                   , searched);
    }
    if (dir[0] != '/' && dir[0] != '\\' && !(dir[0] && dir[1] == ':')) {   /* relative: to the current folder */
        char *cwd = SDL_GetCurrentDirectory();   /* ends in a separator */
        char *abs = NULL;

        if (cwd != NULL && SDL_asprintf(&abs, "%s%s", cwd, dir) > 0) {
            SDL_free(dir);
            dir = abs;
        }
        SDL_free(cwd);
    }
#ifdef SDL_PLATFORM_ANDROID
    SaveDataDir(dir);
#endif
    g_port.dataDir = dir;
}

int Port_TryCreateWindow(SDL_WindowFlags flags) {
    flags |= SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (g_port.convertDir != NULL || Port_MixBuilding() || s_mixScan) {
        flags |= SDL_WINDOW_HIDDEN;     /* converting: nothing is shown */
        g_port.fullscreen = 0;
    }
    if (Port_ViewerHeadless()) {
        flags |= SDL_WINDOW_HIDDEN;     /* the viewer's frames go to the data browser */
        g_port.fullscreen = 0;
    }
    if (g_port.fullscreen) {
        flags |= SDL_WINDOW_FULLSCREEN;
    }
    g_port.window = SDL_CreateWindow("Hot Wheels: Velocity X", g_port.winW ? g_port.winW : 640 * g_port.scale,
                                     g_port.winH ? g_port.winH : 480 * g_port.scale, flags);
    if (g_port.window == NULL) {
        return 0;
    }
    if (SDL_getenv("HWVX_TESTDRIVE") != NULL && SDL_atoi(SDL_getenv("HWVX_TESTDRIVE")) != 0) {
        /* the editor's test drive: in front of the editor (a covered window
         * also stalls SDL_GPU on Metal) */
        SDL_RaiseWindow(g_port.window);
    }
    /* a saved resolution is the display mode when fullscreen */
    if (g_port.fullscreen && g_port.winW) {
        Port_GfxSetFullscreenMode(g_port.winW, g_port.winH);
        SDL_SetWindowFullscreen(g_port.window, true);
    }
    return 1;
}

void Port_CreateWindow(SDL_WindowFlags flags) {
    if (!Port_TryCreateWindow(flags)) {
        Port_Fatal("SDL_CreateWindow failed: %s", SDL_GetError());
    }
}

/* ---- Main_NGC.c replacements ------------------------------------------- */

/* The GameCube's reset to the system menu ("Yes, Quit" on the quit screen,
 * interface event 0x19): on PC, back to the desktop. */
void ForceIPLReset(void) {
    m_ilpreset_803C7620 = 1;
    m_reset = 1;
    g_port.quit = 1;
}

s32 Init_Display(void) {
    g_viewID = Gfx_CreateView(0, 640, 480);
    return g_viewID >= 0;
}

void Main_Shutdown_NGC(void) {
}

/* The game runs one background loader thread (see os_thread.c). */
s32 RunThread(void *(*func)(void *)) {
    BOOL enabled;

    OSCreateThread(Thread, func, NULL, ThreadStack + sizeof(ThreadStack), sizeof(ThreadStack), 0x10, 1);
    enabled = OSDisableInterrupts();
    OSResumeThread(Thread);
    OSRestoreInterrupts(enabled);
    NGC_Thread_On = 1;
    return 1;
}

s8 isInThread(void) {
    return (s8)(OSGetCurrentThread() == (void *)Thread);
}

void EndThread(void) {
    s32 val;
    NGC_Thread_On = 0;
    OSExitThread(&val);
}

void TextureManager_ReleaseCache(void) {
}

void InitMem(void) {
    /* The whole game heap is the port arena (see os.c); no XFBs needed. */
    void *lo = OSGetArenaLo();
    void *hi = OSGetArenaHi();

    lo = OSInitAlloc(lo, hi, 1);
    lo = (void *)(((uintptr_t)lo + 0x1F) & ~(uintptr_t)0x1F);
    hi = (void *)((uintptr_t)hi & ~(uintptr_t)0x1F);
    OSSetCurrentHeap(OSCreateHeap(lo, hi));
    OSSetArenaLo(hi);
}

void InitRenderMode(void *mode) {
    (void)mode;
}

void InitVI(void) {
}

void GetSystemDate(s32 *year, s32 *month, s32 *day, s32 *hour, s32 *minute) {
    SDL_DateTime dt;
    SDL_Time now;

    SDL_GetCurrentTime(&now);
    SDL_TimeToDateTime(now, &dt, true);
    *year = dt.year;
    *month = dt.month;
    *day = dt.day;
    *hour = dt.hour;
    *minute = dt.minute;
}

/* The game heap: PORT_ARENA_SIZE, or HWVX_ARENA_MB (8 - 1024; under 32 only to test running out). */
static u32 Port_ArenaSize(void) {
    const char *e = SDL_getenv("HWVX_ARENA_MB");
    long mb = e != NULL ? SDL_strtol(e, NULL, 10) : 0;

    if (mb == 0) {
        return PORT_ARENA_SIZE;
    }
    if (mb < 8 || mb > 1024) {
        Port_Log("HWVX_ARENA_MB=%s: 8 to 1024; the game heap stays %u MB", e, PORT_ARENA_SIZE >> 20);
        return PORT_ARENA_SIZE;
    }
    return (u32)mb << 20;
}

/* ---- main -------------------------------------------------------------- */

static const char *s_convertSource;

/* Boot split out of main() so an embedder (HWVX-Godot's GDExtension host)
 * can run the game loop between its own frames: hwvx_boot once, hwvx_step
 * per frame, hwvx_shutdown once. Returns 0 when the game could not start. */
int hwvx_boot(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);   /* a redirected log flushes per line, so a
                                         * killed or crashed run still leaves it */
    Port_LogToRedirectedStderr();   /* Windows: a pipe given (the editor) gets the log */
    ParseArgs(argc, argv);
    if (g_port.convertDir != NULL || (s_mixRecipe != NULL && (s_mixBuild || s_mixScan))) {
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");  /* the converter shows nothing: no Dock icon either */
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        Port_Fatal("SDL_Init failed: %s", SDL_GetError());
    }
    if (g_port.convertDir != NULL) {
        /* the converter (game/Port_Convert.c): the data given, the cache written there */
        if (g_port.dataDir == NULL) {
            Port_Fatal("--convert-xdl needs --data PATH");
        }
        s_convertSource = g_port.dataDir;
        Xdl_Use(g_port.convertDir, 0, 1);
        Port_ConvertBegin();
    } else if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {  /* no sound is not fatal (ax.c runs silently) */
        Port_Log("audio: %s", SDL_GetError());
    }
    FindDataDir();
    Port_InitHandles(Port_ArenaSize());
    /* the renderer: --renderer or HWVX_RENDERER, else graphics.cfg's (the
     * launcher may have just changed it); one that fails to start falls back
     * to Auto (the platform's default), then to OpenGL (none on Android) */
    {
        int want = s_rendererOverride >= 0 ? s_rendererOverride : g_port.renderer;
        int tries[3], n = 0, k, opened = 0;

        if (want <= PORT_RENDERER_AUTO || want >= PORT_RENDERER_COUNT) {
            want = Port_RendererDefault();
        }
        tries[n++] = want;
        if (Port_RendererDefault() != want) {
            tries[n++] = Port_RendererDefault();
        }
#ifndef SDL_PLATFORM_ANDROID
        if (want != PORT_RENDERER_OPENGL && Port_RendererDefault() != PORT_RENDERER_OPENGL) {
            tries[n++] = PORT_RENDERER_OPENGL;
        }
#endif
        for (k = 0; k < n && !opened; k++) {
            if (k > 0) {
                Port_Log("renderer %s failed: falling back to %s%s", Port_RendererName(tries[k - 1]),
                         Port_RendererName(tries[k]), tries[k] == Port_RendererDefault() ? " (auto)" : "");
            }
            UseRenderer(tries[k]);
            opened = g_gxr->open();
        }
        if (!opened) {
            Port_Fatal("No renderer could start (%s last): %s", Port_RendererName(tries[n - 1]), SDL_GetError());
        }
    }

    OSInit();
    DVDInit();
    VIInit();
    PADInit();
    CARDInit();
    InitRenderMode(NULL);
    InitMem();
    srand(Port_Seed((unsigned)time(NULL)));

    if (!Main_Init()) {
        Port_Fatal("Main_Init failed");
    }
    if (Port_MixBuilding()) {
        /* --mix-build: every pack through the loader into the cache, then out */
        u32 failed, n = PortMix_BuildAll(&failed);

        Port_Log("mix: %u packs converted for %s", (unsigned)n, Port_MixName());
        exit(Port_MixBuildFinish(n, failed) ? 0 : 1);
    }
    if (s_mixScan) {
        /* --mix-scan: the builder's first pass alone, for a mixed game played unbuilt */
        exit(PortMix_ScanUi() ? 0 : 1);
    }
    if (g_port.convertDir != NULL) {
        int failed = Disc_IsOpen() ? 1 : Port_ConvertRun(g_port.dataDir, s_convertSource, g_port.convertDir);

        if (Disc_IsOpen()) {
            printf("@error a disc image is not converted: extract its files\n");
        }
        fflush(stdout);
        _Exit(failed);      /* nothing of the game to shut down */
    }
    m_ilpreset_803C7620 = 0;
    m_reset = 0;
    g_resetTicks = OSGetTime();
    return 1;
}

/* One iteration of the game's while (!g_port.quit) body: the disc status,
 * Main_Loop, and the shithack flag it sets. Returns 0 when Main_Loop asks
 * the loop to end. */
int hwvx_step(void) {
    m_cd_drive_status = DVDGetDriveStatus();
    if (!Main_Loop()) {
        return 0;
    }
    shithack = 1;
    return 1;
}

/* Undo hwvx_boot: the game's shutdown, the renderer, the window, SDL. */
void hwvx_shutdown(void) {
    Main_Shutdown();
    Main_Shutdown_NGC();

    Audio_PortShutdown();
    g_gxr->close();
    SDL_DestroyWindow(g_port.window);
    SDL_Quit();
}

int main(int argc, char **argv) {
    if (!hwvx_boot(argc, argv)) {
        return 1;
    }
    while (!g_port.quit && hwvx_step()) {
    }
    hwvx_shutdown();
    return 0;
}
