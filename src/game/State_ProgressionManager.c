#include <SDL3/SDL.h>
#include "common.h"
#include "Port_Proto.h"
#include "Port_Content.h"
#include "Port_Online.h"
#include "Port_BattleItems.h"
#include "Port_Level.h"
#include "Port_World.h"
#include "Port_BattleAI.h"
#include "Port_BattleControl.h"   /* the extra tiles follow the level's control actions */
#include "World.h"

/* The world's tile car array on the heap, when the round's Opponents count
 * outgrew its AI spawn tiles (the load path below); one copy per load. */
static TileCar *s_battleTileCars;

/* Car ids taken this load: the repeated tiles' picks (reserved below before
 * the world's own tiles load), so the miss fallback's other ids skip them
 * and no two tiles end on one car. Cleared as the load starts. Sized to the
 * registry's id ceiling: a prototype ISO's HW_Cars TOC runs past the retail
 * 0x21 (its three extra cars are ids 33-35, Port_ContentData.c), and
 * Port_ContentCount says how many the world can actually load. */
static u8 s_battleCarUsed[PORT_CONTENT_ID_MAX + 1];

/* The world being loaded. */
#define WORLD() ((World *)GETP(g_worldData.world))

/* The progression script being played (g_GameProgressionState). */
typedef struct GameProgressionState {
    PTR32(ProgScript) script;   /* 0x00 NULL: the demo (DemoLand) */
    s32 phase;                  /* 0x04 0: the level's intro steps, 1: playing, 2: win/lose steps */
    s32 index;                  /* 0x08 level (StateProgressionManager_SetProgressionID's sub ID) */
    u32 step;                   /* 0x0C in the phase's sequence */
    s8 loaded;                  /* 0x10 the step's interface pack is loaded (its id) */
    u8 pad11[3];                /* 0x11 */
    s32 worldState;             /* 0x14 LoadWorldProcess state, 7: loaded */
    u8 pad18[4];                /* 0x18 */
    PTR32(char) packName;       /* 0x1C */
} GameProgressionState;
_Static_assert(sizeof(GameProgressionState) == 0x20, "GameProgressionState size");

extern GameProgressionState g_GameProgressionState;

void StateProgressionManager_SetProgressionID(s32 id, s32 subID) {
    extern s32 g_GameProgressionID;
    g_GameProgressionID = id;
    g_GameProgressionState.index = subID;
}

void StateProgressionManager_GetProgressionID(s32 *id, s32 *subID) {
    extern s32 g_GameProgressionID;
    *id = g_GameProgressionID;
    *subID = g_GameProgressionState.index;
}
extern u8 g_bRestartCurrentLevel[];  /* typed per function below */

void StateProgressionManager_RestartCurrentLevel(void) {
    #define g_bRestartCurrentLevel (*(u8 *)(void *)&g_bRestartCurrentLevel)
    g_bRestartCurrentLevel = 1;
    ExitStateGamePlay(0xB);
#undef g_bRestartCurrentLevel
}
extern u8 g_GameProgressionEndState[];  /* typed per function below */

s32 StateProgressionManager_Init(s32 prevState) {
    extern s32 g_GameProgressionID;
    #define g_GameProgressionEndState ((s32 *)(void *)&g_GameProgressionEndState)
    #define g_bRestartCurrentLevel (*(s8 *)(void *)&g_bRestartCurrentLevel)
    void *camera = NULL;   /* port: set only when no camera exists yet (as StateGameManager_Init) */
    s32 *script;
    Vector4 min;
    Vector4 max;

    ShowStats_Init();
    Gfx_TextureManager_Init();
    StateGameManager_RefreshMCPTextures();
    ProcessManager_Init();
    ProcessManager_Add("TimeHandler", NULL, TimeHandler_Heartbeat, 0, 0);
    ProcessManager_Add("Input", Input_Init, Input_Heartbeat, 0, 1);
    ProcessManager_Add("SoundManager", SoundManager_Init, SoundManager_Heartbeat, 0, 1);
    ProcessManager_Add("Interface", InterfaceManager_Init, InterfaceManager_Heartbeat, (s32)HND(InterfaceManager_Render), 1);
    ProcessManager_Add("Particles", ParticleManager_Init, ParticleManager_Heartbeat, (s32)HND(ParticleManager_Render), 0);
    ProcessManager_Add("Shader", NULL, ShaderHolder_Heartbeat, 0, 0);
    ProcessManager_Add("ThingManager", ThingManager_DARYL_Init, ThingManager_DARYL_Heartbeat, (s32)HND(ThingManager_DARYL_Render), 0);
    ProcessManager_Add("LidHandler", LidHandler_Init, LidHandler_Heartbeat, 0, 1);
    Gfx_FontManager_Init();
    Gfx_SetEnviroMapMode(1);
    CameraManager_Init();
    ViewManager_Init();
    PlayerManager_Init();
    PlayerManager_NewHumanPlayer();
    min.x = min.y = min.z = -500.0f;
    max.x = max.y = max.z = 500.0f;
    Grid_Init(&min, &max, 0x10, 0x10);
    if (CAMERA_MANAGER->count == 0) {
        camera = CameraManager_GetNewCamera();
    }
    ViewManager_SetCamera(camera, 0);
    GameSettings_GetMCP();
    if (GameSettings_GetCodeVariable(0x12D, 0) == 4) {
        GameSettings_SetCodeVariable(0x12D, 0, 0);
    }
    if (prevState == 0xC && GameSettings_GetCodeVariable(0x198, 0) != 0) {
        prevState = 2;
    }
    switch (prevState) {
    case 2:
    case 11:
        script = (s32 *)PTR(StateGameManager_GetProgScript(g_GameProgressionID));
        SETP(g_GameProgressionState.script, (ProgScript *)script);
        g_GameProgressionState.phase = 0;
        g_GameProgressionState.step = 0;
        g_GameProgressionState.loaded = 0;
        g_GameProgressionState.worldState = 0;
        if (g_GameProgressionState.index >= script[0]) {
            g_GameProgressionState.index = 0;
        }
        g_GameProgressionEndState[0] = 4;
        g_GameProgressionEndState[1] = 0;
        /* port: which level (-1: one of the script's own; else a registered
         * track's, Port_Content.h), for the tests' greps */
        Port_Log("progression: script %d level %d of %d, registered track %d", (int)g_GameProgressionID,
                 (int)g_GameProgressionState.index, (int)script[0],
                 (int)Port_ContentTrackOfLevel(g_GameProgressionID, g_GameProgressionState.index));
        break;
    case 5:
        g_GameProgressionState.worldState = 0;
        if (GETP(g_GameProgressionState.script) == NULL) {
            return 1;
        }
        if (g_bRestartCurrentLevel) {
            g_GameProgressionState.phase = 0;
            g_GameProgressionState.step = 0;
        } else {
            g_GameProgressionState.step = 0;
            g_GameProgressionState.phase = 2;
        }
        break;
    case 3:
        if (GameSettings_GetCodeVariable(0x198, 0) != 0) {
            StateManager_QueueChange(2);
            return 1;
        }
        if (GETP(g_GameProgressionState.script) == NULL) {
            return 0;
        }
        switch (g_GameProgressionState.phase) {
        case 0:
        case 2:
            g_GameProgressionState.step++;
            break;
        case 1:
            break;
        }
        break;
    case 12:
        g_GameProgressionState.phase = 1;
        g_GameProgressionState.worldState = 0;
        break;
    default:
        return 0;
    }
    return 1;
#undef g_GameProgressionEndState
#undef g_bRestartCurrentLevel
}

s32 StateProgressionManager_Heartbeat(void) {
    #define g_GameProgressionEndState ((u32 *)(void *)&g_GameProgressionEndState)
    extern s8 g_bLoadingDemoLand;
    static s32 loadingInterfaceID;
    char buf[512];
    char *world;
    ProgLevel *level;
    ProgSequence *seq;
    ProgPack *pack;
    void *dataPack;
    s32 id;
    s32 phase;

    level = NULL;
    if (GETP(g_GameProgressionState.script) != NULL) {
        level = &GETP(GETP(g_GameProgressionState.script)->levels)[g_GameProgressionState.index];
        if (g_GameProgressionState.index >= GETP(g_GameProgressionState.script)->count || g_GameProgressionState.index < 0) {
            if (GameSettings_GetCodeVariable(0x198, 0) != 0) {
                StateManager_GotoState(0xC);
            } else {
                StateManager_GotoState(2);
            }
            return 1;
        }
        world = GETP(level->world);
    } else {
        world = "DemoLand";
        g_bLoadingDemoLand = 1;
    }
    phase = g_GameProgressionState.phase;
    if (phase == 0 && g_GameProgressionState.step == 0 && !g_GameProgressionState.loaded && Port_StartSkipsOpening()) {
        g_GameProgressionState.phase = phase = 1;   /* port: HWVX_START=race, testing: straight into the level */
    }
    switch (phase) {
    case 0:
    case 2:
        if (phase == 0) {
            seq = (ProgSequence *)level;
        } else if (g_GameProgressionEndState[0] == 4) {
            /* port: >= (the GameCube tested >, reading one sequence past the table for an
             * end_level arg equal to the count; a shared level's arg is untrusted) */
            if (g_GameProgressionEndState[1] >= level->win.count) {
                StateManager_GotoState(2);
                return 1;
            }
            seq = &GETP(level->win.seqs)[g_GameProgressionEndState[1]];
        } else {
            if (g_GameProgressionEndState[1] >= level->lose.count) {   /* port: as above */
                StateManager_GotoState(2);
                return 1;
            }
            seq = &GETP(level->lose.seqs)[g_GameProgressionEndState[1]];
        }
        if (g_GameProgressionState.step >= seq->count) {
            if (phase == 0) {
                g_GameProgressionState.phase = 1;
            } else {
                g_GameProgressionState.index += GETP((g_GameProgressionEndState[0] == 4 ? &level->win : &level->lose)->seqs)[g_GameProgressionEndState[1]].advance;
                g_GameProgressionState.phase = 0;
                g_GameProgressionState.worldState = 0;
                g_GameProgressionState.step = 0;
            }
        } else {
            switch (GETP(seq->steps)[g_GameProgressionState.step].type) {
            case 0:
                StateMovie_SetMovieToPlay(HND(GETP(GETP(seq->steps)[g_GameProgressionState.step].data)));
                StateManager_QueueChange(3);
                break;
            case 1:
                if (!g_GameProgressionState.loaded) {
                    pack = GETP(GETP(seq->steps)[g_GameProgressionState.step].data);
                    GameSettings_GetMCP();
                    dataPack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(GETP(pack->name), 1, pack->id, 0), 1, 1);
                    if (dataPack == NULL) {
                        sprintf(buf, "Could not load data pack %s (%d)XXXXXXXXXXXXXXXXX\n", GETP(pack->name), pack->id);
                    }
                    InterfaceManager_Create(DataPack_GetScript(dataPack, pack->id), 0, 0);
                    g_GameProgressionState.loaded = 1;
                } else if (InterfaceManager_GetTotalActiveInterfaces() == 0) {
                    pack = GETP(GETP(seq->steps)[g_GameProgressionState.step].data);
                    g_GameProgressionState.loaded = 0;
                    g_GameProgressionState.step++;
                    FileStreaming_ReleaseDataPack(FileStreaming_GetPackID(GETP(pack->name), 1, pack->id), 1);
                    FileStreaming_HeartBeat();
                    SoundManager_Init();
                } else {
                    ShowStats_StartFrame();
                    ViewManager_PrepForRender();
                    ProcessManager_Heartbeat(0);
                    ShowStats_BeginScene();
                    ProcessManager_Render(1);
                    ShowStats_EndScene();
                }
                break;
            }
        }
        break;
    case 1:
        if (GETP(g_GameProgressionState.script) != NULL && !g_GameProgressionState.loaded && GETP(GETP(level->pack)->name) != NULL) {
            ProcessManager_Release("XXXXXXX");
            DataPack_EnableLoadingSounds(0);
            id = FileStreaming_LoadDataPack(GETP(GETP(level->pack)->name), 1, GETP(level->pack)->id, 0);
            DataPack_EnableLoadingSounds(1);
            loadingInterfaceID = InterfaceManager_Create(DataPack_GetScript(FileStreaming_InitializeDataPack(id, 1, 1), GETP(level->pack)->id), 0, 0);
            g_GameProgressionState.loaded = 1;
        }
        ShowStats_StartFrame();
        ProcessManager_Heartbeat(0);
        ShowStats_BeginScene();
        ProcessManager_Render(1);
        ShowStats_EndScene();
        if (g_GameProgressionState.worldState != 7) {
            /* One call per frame made the world load take one retrace per step:
             * the loading thread a step starts only gets to run in the gap this
             * frame leaves before the next retrace, and Port_GiantLock waits
             * for it there, so loading kept pace with the frame rate and not
             * with the storage, whose reads cost almost nothing. Run the steps
             * back to back instead. They read inline (LoadWorldProcess no
             * longer starts the loading thread), and the burst gives the frame
             * back when the world is loaded, when it fails, when a threaded
             * load started elsewhere has the loader busy, or once this frame's
             * share of the work is done, so a load that outlasts a frame still
             * repaints the loading screen and still answers the window. */
            OSTime started = OSGetTime();
            u32 steps = 0;
            s32 state;

            do {
                state = LoadWorldProcess(world, 0);
                g_GameProgressionState.worldState = state;
                steps++;
            } while (state != 7 && state != 8 && !IsLoadingThreadRunning() &&
                     steps < 0x10000 &&
                     (Port_FixedStepUs() != 0 || (OSGetTime() - started) < OSMillisecondsToTicks(250)));
            switch (g_GameProgressionState.worldState) {
            case 8:
                g_GameProgressionState.worldState = 7;
                break;
            case 7:
                if (g_GameProgressionState.loaded) {
                    InterfaceManager_EndInterface(loadingInterfaceID);
                }
                break;
            }
        } else if (g_GameProgressionState.worldState == 7 && InterfaceManager_GetTotalActiveInterfaces() == 0) {
            if (g_GameProgressionState.loaded) {
                FileStreaming_ReleaseDataPack(FileStreaming_GetPackID(GETP(GETP(level->pack)->name), 1, GETP(level->pack)->id), 1);
                g_GameProgressionState.loaded = 0;
            }
            DataPack_CloseFiles();
            StateManager_QueueChange(5);
        }
        break;
    }
    return 1;
#undef g_GameProgressionEndState
}

s32 StateProgressionManager_Shutdown(void) {
    u32 var_r31;

    PlayerManager_Release();
    if (g_GameProgressionState.loaded != 0) {
        FileStreaming_ReleaseDataPack(FileStreaming_GetPackID(GETP(g_GameProgressionState.packName), 1, (s8)g_GameProgressionState.loaded), 1);
        g_GameProgressionState.loaded = 0;
    }
    FileStreaming_ReleaseAllDataPacks(1, 1);
    if (g_GameProgressionState.worldState != 7) {
        var_r31 = 0U;
        do {
            if (var_r31 != 3U) {
                FileStreaming_ReleaseAllDataPacks(1, 1);
            }
            var_r31 += 1;
        } while (var_r31 < 0xBU);
    }
    return 1;
}

s32 ActionEndLevel(s32 *arg0)
{
    #define g_bRestartCurrentLevel (*(u8 *)(void *)&g_bRestartCurrentLevel)
    #define g_GameProgressionEndState ((s32 *)(void *)&g_GameProgressionEndState)

    Port_Log("progression: the level ends: %s (sequence %d)", arg0[0] == 4 ? "won" : "lost", (int)arg0[1]);  /* port: tests */
    if (GameSettings_GetCodeVariable(0x198, 0) != 0) {
        ExitStateGamePlay(0xC);
    } else {
        g_bRestartCurrentLevel = 0;
        g_GameProgressionEndState[0] = arg0[0];
        g_GameProgressionEndState[1] = arg0[1];
        ExitStateGamePlay(0xB);
    }
    return 1;
#undef g_GameProgressionEndState
#undef g_bRestartCurrentLevel
}

/* One step of a world load: 0 the world pack, 1 its quadrant packs, 2 the
 * collision pack, 4 the shared item-carrying pack, 5 the item packs (one item
 * per call), 6 the vehicle packs (one car per call), then World_Init and
 * World_Refresh on the way to 7. Every pack is read here, on this thread:
 * handing a read to the loading thread used to put it a retrace away, because
 * that thread only runs in the gap a frame leaves, which is what tied loading
 * to the frame rate. The caller repeats this call as fast as the work allows.
 * `loaded` was the original's "use the loading thread" flag; it is kept for
 * the signature and ignored. */
/* port: the loader's state is static and only goes back to the start when a world
 * loads; after a failure (state 8) the next call carried on from where that one
 * stopped. The viewer loads world after world and resets it after a failure. */
static s8 s_loadReset;

void LoadWorldProcess_Reset(void)
{
    s_loadReset = 1;
}

s32 LoadWorldProcess(char *world, s8 loaded)
{
    static s32 newLoadingState;
    static s32 curLoadingState = 7;
    static u32 packID;
    static u32 iterationNum;
    static u32 quadrantNum;
    static TileCar *pPlayer1Car;
    static u32 totalQuads;
    static WorldQuad *pQuadsToLoad[50];
    static s8 bLoadingItems;
    static s32 numAIToActivate;
    static u32 randOffset;
    extern s8 g_bLoadingDemoLand;
    QuadItem *item;
    u32 id;
    s32 roll;   /* port: Port_BattleItemsRoll's, -1 none */
    char *name;
    TileCar *car;
    MCP *mcp;
    u32 cnt;
    u32 i;
    u32 j;
    WorldQuad *quad;
    u32 max;
    void *dp;

    if (s_loadReset) {
        s_loadReset = 0;
        newLoadingState = 0;
        curLoadingState = 7;
    }
    switch (newLoadingState)
    {
    case 0:
        if (newLoadingState != curLoadingState)
        {
            ShaderHolder_Init();
            g_worldData.resetQuads = 1;
            packID = FileStreaming_LoadDataPack(world, 4, 0, 0);
            curLoadingState = newLoadingState;
        }
        if (!IsLoadingThreadRunning())
        {
            g_worldData.worldPack = (s32)HND((dp = FileStreaming_InitializeDataPack(packID, 4, 0)));
            if (dp == NULL)
            {
                return 8;
            }
            if ((SETP(g_worldData.world, SLOT_LOAD(void *, dp))) == 0)
            {
                return 8;
            }
            Port_ProtoWorldLoaded(dp);  /* port: a prototype world in the release's layout */
            {
                /* port: a registered track's level of its own (Port_Level.h): as soon as the
                 * world pack is in, before the quadrants, cars and items load from its arrays
                 * (a level appends to them) and before the refresh activates the triggers */
                extern s32 g_GameProgressionID;
                int track = GETP(g_GameProgressionState.script) != NULL ?
                                Port_ContentTrackOfLevel((u32)g_GameProgressionID, (u32)g_GameProgressionState.index) : -1;

                Port_LevelWorldLoaded(dp, world, track);
                /* port: a custom world composed over this level (Port_World.h) */
                Port_WorldLoaded(dp, track);
            }
            newLoadingState = 1;
        }
        return newLoadingState;
    case 1:
        if (newLoadingState != curLoadingState)
        {
            packID = FileStreaming_LoadDataPack(GETP(WORLD()->quadPackName), 6, WORLD()->quadPackID, 0);
            curLoadingState = newLoadingState;
        }
        if (!IsLoadingThreadRunning())
        {
            g_worldData.quadPack = (s32)HND((dp = FileStreaming_InitializeDataPack(packID, 6, 0)));
            if (dp == NULL)
            {
                return 8;
            }
            newLoadingState = 2;
        }
        return newLoadingState;
    case 2:
        if (newLoadingState != curLoadingState)
        {
            packID = FileStreaming_LoadDataPack(GETP(WORLD()->collisionPackName), 5, WORLD()->collisionPackID, 0);
            curLoadingState = newLoadingState;
        }
        if (!IsLoadingThreadRunning())
        {
            g_worldData.collisionPack = (s32)HND((dp = FileStreaming_InitializeDataPack(packID, 5, 0)));
            if (dp == NULL)
            {
                return 8;
            }
            if (((WorldCollision *)SLOT_LOAD(void *, dp))->version != 0xD)
            {
                return 8;
            }
            Port_WorldCollisionLoaded();   /* port: a custom world's own grid (Port_World.h) */
            FileStreaming_InitializeAllQuads();
            newLoadingState = 4;
        }
        return newLoadingState;
    case 3:
        if (newLoadingState != curLoadingState)
        {
            curLoadingState = newLoadingState;
            FileStreaming_InitializeAllQuads();
            iterationNum = 0;
            SDL_memset(s_battleCarUsed, 0, sizeof(s_battleCarUsed));
            Port_BattleControlSetBase(0);   /* no battle copy this load: the mirror stays off */
            totalQuads = 0;
            pPlayer1Car = NULL;
            for (i = 0; i < WORLD()->numTileCars; i++)
            {
                car = &GETP(WORLD()->tileCars)[i];
                if (car->port == 1)
                {
                    pPlayer1Car = car;
                    break;
                }
            }
            if (FileStreaming_GetNumAvailableQuadPacks() >= WORLD()->numQuads)
            {
                for (i = 0; i < WORLD()->numQuads; i++)
                {
                    pQuadsToLoad[totalQuads++] = &GETP(WORLD()->quads)[i];
                }
            }
            else
            {
                for (i = 0; i < WORLD()->numQuads; i++)
                {
                    if (GETP(GETP(WORLD()->quads)[i].bsp) == NULL)
                    {
                        pQuadsToLoad[totalQuads++] = &GETP(WORLD()->quads)[i];
                    }
                    else if (pPlayer1Car != NULL && BSPN0_CollideWithVector(GETP(GETP(WORLD()->quads)[i].bsp), pPlayer1Car))
                    {
                        quad = &GETP(WORLD()->quads)[i];
                        pQuadsToLoad[totalQuads++] = quad;
                        for (j = 0; j < quad->numNeighbors; j++)
                        {
                            pQuadsToLoad[totalQuads++] = &GETP(WORLD()->quads)[GETP(quad->neighbors)[j]];
                        }
                        break;
                    }
                }
            }
        }
        if (!IsLoadingThreadRunning())
        {
            if (iterationNum < totalQuads)
            {
                FileStreaming_LoadQuadPacks(&pQuadsToLoad[iterationNum++], 1, 0);
            }
            else
            {
                newLoadingState = 4;
            }
        }
        return newLoadingState;
    case 4:
        if (newLoadingState != curLoadingState)
        {
            curLoadingState = newLoadingState;
            iterationNum = 0;
            totalQuads = 0;
            packID = -1;
            if (WORLD()->numTileCars == 0 || GETP(GETP(WORLD()->tileCars)->info) != NULL)
            {
                return newLoadingState = 5;
            }
        }
        if (!IsLoadingThreadRunning())
        {
            name = NULL;
            switch (iterationNum)
            {
            case 0:
                mcp = GameSettings_GetMCP();
                if (mcp != NULL)
                {
                    name = GETP(mcp->sharePack);
                }
                break;
            case 1:
                return newLoadingState = 5;
            }
            if (name == NULL)
            {
                iterationNum++;
            }
            else if (packID == -1)
            {
                packID = FileStreaming_LoadDataPack(name, 8, 1, 0);
            }
            else
            {
                FileStreaming_InitializeDataPack(packID, 8, 1);
                packID = -1;
                iterationNum++;
            }
        }
        return newLoadingState;
    case 5:
        if (newLoadingState != curLoadingState)
        {
            mcp = GameSettings_GetMCP();
            quadrantNum = 0;
            iterationNum = 0;
            bLoadingItems = 1;
            curLoadingState = newLoadingState;
            DataPack_RefreshPtrs((void *)PTR(g_worldData.worldPack));
            DataPack_RefreshPtrs((void *)PTR(g_worldData.quadPack));
            DataPack_RefreshPtrs((void *)PTR(g_worldData.collisionPack));
            Port_OnlineExpandSpawns(WORLD());   /* port: Joyride, online */
            if (mcp != NULL && GETP(GETP(WORLD()->gameData)->itemPack) != NULL && mcp->skipWorldPacks == 0)
            {
                packID = FileStreaming_LoadDataPack(GETP(GETP(WORLD()->gameData)->itemPack), 8, 3, 0);
            }
        }
        if (!IsLoadingThreadRunning())
        {
            if (quadrantNum < WORLD()->numQuads)
            {
                if (iterationNum < GETP(GETP(WORLD()->quads)[quadrantNum].contents)->numItems)
                {
                    if (bLoadingItems)
                    {
                        item = &GETP(GETP(GETP(WORLD()->quads)[quadrantNum].contents)->items)[iterationNum++];
                        if (GETP(item->record) == NULL)
                        {
                            name = GETP(GETP(WORLD()->gameData)->itemPack);
                            id = item->id;
                            switch (GameSettings_GetCodeVariable(0x134, 0))
                            {
                            case 0:
                                item->id = 0xFFFF;
                                break;
                            case 1:
                                if (id == 0xFFFF)
                                {
                                    roll = Port_BattleItemsRoll(item->lo, item->hi, quadrantNum, iterationNum);   /* port: as RandomNumberGenerator_GetRandomInteger offline; battles: without the weapons switched off */
                                    if (roll < 0) {   /* port: every weapon in range off: an empty point */
                                        item->id = 0xFFFF;
                                        break;
                                    }
                                    id = (u32)roll;
                                }
                                if (GameSettings_GetGameType() == 0 && id == 3 && GameSettings_IsCheatEnabled(8))
                                {
                                    id = 0x4D;
                                }
                                item->id = id;
                                FileStreaming_LoadDataPack(name, 2, id, 0);
                                break;
                            case 2:
                                roll = Port_BattleItemsRoll(item->lo, item->hi, quadrantNum, iterationNum);   /* port: as RandomNumberGenerator_GetRandomInteger offline; battles: without the weapons switched off */
                                if (roll < 0) {   /* port: every weapon in range off: an empty point */
                                    item->id = 0xFFFF;
                                    break;
                                }
                                id = (u32)roll;
                                if (GameSettings_GetGameType() == 0 && id == 3 && GameSettings_IsCheatEnabled(8))
                                {
                                    id = 0x4D;
                                }
                                item->id = id;
                                FileStreaming_LoadDataPack(name, 2, id, 0);
                                break;
                            }
                        }
                    }
                    else
                    {
                        item = &GETP(GETP(GETP(WORLD()->quads)[quadrantNum].contents)->items)[iterationNum++];
                        if (GETP(item->record) == NULL && item->id != 0xFFFF)
                        {
                            id = item->id;
                            if ((dp = FileStreaming_InitializeDataPack(FileStreaming_GetPackID(GETP(GETP(WORLD()->gameData)->itemPack), 2, id), 2, 1)) == NULL)
                            {
                                return 8;
                            }
                            SETP(item->record, DataPack_GetScript(dp, id));
                        }
                    }
                }
                else
                {
                    quadrantNum++;
                    iterationNum = 0;
                }
            }
            else if (bLoadingItems)
            {
                quadrantNum = 0;
                iterationNum = 0;
                bLoadingItems = 0;
            }
            else
            {
                for (i = 0; i < World_GetTotalTiles_Car(); i++)   /* port: and online's own spawns */
                {
                    car = World_GetTileCar(i);
                    if (car->item2ID != 0xFF && GETP(car->item2) == NULL)
                    {
                        packID = FileStreaming_LoadDataPack(GETP(GETP(WORLD()->gameData)->itemPack), 2, car->item2ID, 0);
                        if ((dp = FileStreaming_InitializeDataPack(packID, 2, 1)) == NULL)
                        {
                            Port_Log("progression: tile %d: no item2 pack 0x%02X: the loading stops there", (int)i, (unsigned)car->item2ID);   /* EXPERIMENT */
                            return 8;
                        }
                        SETP(car->item2, DataPack_GetScript(dp, car->item2ID));
                    }
                    if (car->itemID != 0xFF && GETP(car->item) == NULL)
                    {
                        packID = FileStreaming_LoadDataPack(GETP(GETP(WORLD()->gameData)->itemPack), 2, car->itemID, 0);
                        if ((dp = FileStreaming_InitializeDataPack(packID, 2, 1)) == NULL)
                        {
                            return 8;
                        }
                        SETP(car->item, DataPack_GetScript(dp, car->itemID));
                    }
                    if (Port_OnlineTilePort(car) <= Port_OnlineHumanPorts())   /* port: online, ports 5-8 too */
                    {
                        id = GameSettings_GetCodeVariable(0xCC, Port_OnlineTilePort(car));
                        if (id != -1)
                        {
                            id = Port_ContentItemPack(id);   /* port: the item's pack (the registry's) */
                            if (GameSettings_GetGameType() == 0 && id == 3 && GameSettings_IsCheatEnabled(8))
                            {
                                id = 0x4D;
                            }
                            FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(GETP(GETP(WORLD()->gameData)->itemPack), 2, id, 0), 2, 1);
                        }
                    }
                }
                newLoadingState = 6;
            }
        }
        return newLoadingState;
    case 6:
        if (newLoadingState != curLoadingState)
        {
            mcp = GameSettings_GetMCP();
            iterationNum = 0;
            curLoadingState = newLoadingState;
            if ((s32)GameSettings_GetCodeVariable(0x12D, 0) != 0)
            {
                cnt = 0;
                if (GameSettings_GetCodeVariable(0x198, 0) != 0)
                {
                    j = 0;
                    for (car = GETP(WORLD()->tileCars), i = 0; i < WORLD()->numTileCars; i++)
                    {
                        if (GETP(WORLD()->tileCars)[i].port <= 4)
                        {
                            cnt++;
                        }
                    }
                    cnt = 1;
                    for (i = 0; i < WORLD()->numTileCars; i++)
                    {
                        if (GETP(WORLD()->tileCars)[i].port <= 4)
                        {
                            if (++j > 1)
                            {
                                GETP(WORLD()->tileCars)[i].port = 6;
                            }
                        }
                    }
                }
                else
                {
                    for (i = 1; i <= 4; i++)
                    {
                        if (GameSettings_GetCodeVariable(0xCB, i) != -1)
                        {
                            cnt++;
                        }
                    }
                }
                /* EXPERIMENT (Port_BattleAI.h): the title screen's demo loop
                 * (TitleScreen_RunDemoLoop) writes 0x133 = 3, which is after the test
                 * start's `opponents=`, so here is the last word: HWVX_OPPONENTS=N. */
                {
                    const char *e = getenv("HWVX_OPPONENTS");

                    if (e != NULL && *e != 0) {
                        GameSettings_SetCodeVariable(0x133, 0, (s32)atoi(e));
                    }
                    Port_Log("progression: opponents 0x133 %d, round mode 0x12D %d, %d human"
                             " ports: %d AI cars to activate",
                             (int)GameSettings_GetCodeVariable(0x133, 0),
                             (int)GameSettings_GetCodeVariable(0x12D, 0), (int)cnt,
                             (int)((cnt < GameSettings_GetCodeVariable(0x133, 0) + 1)
                                   ? GameSettings_GetCodeVariable(0x133, 0) + 1 - cnt : 0));
                }
                max = GameSettings_GetCodeVariable(0x133, 0) + 1;
                numAIToActivate = (cnt < max) ? max - cnt : 0;
                /* The Opponents row, past the retail world's three AI spawn
                 * tiles (battle-car-ceiling.md: the level data is not the
                 * wall): the tile car array is copied to the heap and its
                 * last AI spawn repeated, so the loop below finds a tile
                 * for every AI car the round asks for (the 16-car pools,
                 * Port_BattleAI.h). The pack's own array is left alone. */
                {
                    TileCar *tc = GETP(WORLD()->tileCars);
                    u32 k, n = WORLD()->numTileCars, last = 0, ai = 0;
                    s32 want = numAIToActivate;

                    for (k = 0; k < n; k++) {
                        if (tc[k].port > 4) {
                            last = k;
                            ai++;
                        }
                    }
                    if (ai != 0 && want > (s32)ai) {
                        s32 total;
                        TileCar *nw;

                        /* an empty human slot (no car picked for it) becomes an
                         * AI spawn, as the online path does, before the world's
                         * last AI tile is repeated */
                        for (k = 0; k < n; k++) {
                            if (tc[k].port >= 1 && tc[k].port <= 4 &&
                                GameSettings_GetCodeVariable(0xCB, tc[k].port) == -1) {
                                tc[k].port = 6;
                                last = k;
                                ai++;
                            }
                        }
                        total = (s32)n + want - (s32)ai;
                        if (total > PORT_AI_MAX) {
                            total = PORT_AI_MAX;
                        }
                        nw = SDL_realloc(s_battleTileCars, (size_t)total * sizeof(*nw));
                        if (nw != NULL) {
                            f32 yaw = tc[last].rotY;
                            u8 used[PORT_CONTENT_ID_MAX + 1] = {0};   /* the registry's id ceiling: the world's vehiclePackList is its carsPack, whose count a prototype ISO raises past the retail 0x21 */
                            s32 id, count = (s32)Port_ContentCount(PORT_CONTENT_CAR);
                            s32 d;

                            if (count > (s32)sizeof(used)) {
                                count = (s32)sizeof(used);
                            }
                            memcpy(nw, tc, (size_t)n * sizeof(*nw));
                            /* every AI tile's car, the world's three as well
                             * as the repeats: the battle's tile table is this
                             * heap copy and `vehicle` is a global car number
                             * (the world's vehiclePackList is the registry's
                             * carsPack, whose count a prototype ISO raises
                             * past the retail 0x21), so each takes a random
                             * number the human picks (0xCB) and no earlier
                             * tile has — the candidate list is shuffled once
                             * per load, the retail's count-up from a random
                             * offset but without repeats, and nothing repeats
                             * unless the round's cars outnumber the registry's
                             * packs (16 < 33 retail, < 36 on the prototype).
                             * The s_battleCarUsed reserve also keeps the load
                             * path's miss fallback off these ids. */
                            {
                                s32 cand[PORT_CONTENT_ID_MAX + 1];
                                s32 cursor = 0;

                                for (id = 0; id < count; id++) {
                                    cand[id] = id;
                                }
                                for (id = count - 1; id > 0; id--) {
                                    s32 j = RandomNumberGenerator_GetRandomInteger(0, (s32)id);
                                    s32 t = cand[id];
                                    cand[id] = cand[j];
                                    cand[j] = t;
                                }
                                for (k = 0; k < 4; k++) {
                                    id = GameSettings_GetCodeVariable(0xCB, k + 1);
                                    if (id >= 0 && id < (s32)sizeof(used)) {
                                        used[id] = 1;
                                    }
                                }
                                for (k = n; k < (u32)total; k++) {
                                    d = (s32)(k - n);
                                    nw[k] = tc[last];
                                    nw[k].car.h = 0;
                                    /* mode stays the tile's own: the spawn loop ends
                                     * every tile with ActionVehicleChangeMode(car->mode),
                                     * whose case 0 means "despawn" (Action.c) — zeroing
                                     * it here created each copy and released it again
                                     * before the round began */
                                    /* distinct spawn ports, as an appended level's
                                     * starts have (the world's own AI tiles share
                                     * port 6, but a round of 16 keys its per-port
                                     * state, 0x193 and friends, by it) */
                                    nw[k].port = (u8)(7 + d);
                                    /* and fan the one tile's point out across it,
                                     * four side by side and each row of four
                                     * ahead of the last */
                                    nw[k].pos.x = tc[last].pos.x - SDL_cosf(yaw) * (f32)((d % 4) * 24 - 36)
                                                  + SDL_sinf(yaw) * (f32)(d / 4 * 40);
                                    nw[k].pos.z = tc[last].pos.z + SDL_sinf(yaw) * (f32)((d % 4) * 24 - 36)
                                                  + SDL_cosf(yaw) * (f32)(d / 4 * 40);
                                }
                                for (k = 0; k < (u32)total; k++) {
                                    if (nw[k].port <= 4) {
                                        continue;   /* a human tile: the pick owns its id */
                                    }
                                    while (cursor < count && used[cand[cursor]]) {
                                        cursor++;
                                    }
                                    if (cursor < count) {
                                        id = cand[cursor++];
                                        used[id] = 1;
                                        s_battleCarUsed[id] = 1;
                                        nw[k].vehicle = (u32)id;
                                    }
                                }
                            }
                            s_battleTileCars = nw;
                            SETP(WORLD()->tileCars, nw);
                            WORLD()->numTileCars = (u32)total;
                            Port_BattleControlSetBase(n);   /* the level's own tiles: the copies follow its control actions */
                            Port_Log("progression: %d tile cars: %d AI spawns for %d opponents",
                                     (int)total, (int)ai + (int)(total - (s32)n), (int)want);
                        }
                    }
                }
            }
            else
            {
                numAIToActivate = 100000;
            }
            randOffset = RandomNumberGenerator_GetRandomInteger(0, 0x24);
            if (mcp != NULL && GETP(GETP(WORLD()->gameData)->vehiclePackList) != NULL && mcp->skipWorldPacks == 0)
            {
                packID = FileStreaming_LoadDataPack(GETP(GETP(WORLD()->gameData)->vehiclePackList), 8, 2, 0);
            }
        }
        if (!IsLoadingThreadRunning())
        {
            if (iterationNum < World_GetTotalTiles_Car())   /* port: and online's own spawns */
            {
                car = World_GetTileCar(iterationNum++);
                if (GETP(car->info) == NULL)
                {
                    name = GETP(GETP(WORLD()->gameData)->vehiclePackList);
                    id = car->vehicle;
                    if (Port_OnlineTilePort(car) <= Port_OnlineHumanPorts() && GameSettings_GetCodeVariable(0x198, 0) == 0)   /* port: as above */
                    {
                        if (!g_bLoadingDemoLand)
                        {
                            id = GameSettings_GetCodeVariable(0xCB, Port_OnlineTilePort(car));
                            if (id == -1)
                            {
                                return curLoadingState;
                            }
                        }
                    }
                    else if (id == -1 || GameSettings_GetCodeVariable(0x198, 0) != 0)
                    {
                        cnt = GameSettings_GetCodeVariable(0xCB, 1);
                        id = cnt + randOffset;
                        id = (id + iterationNum) % (car->maxVehicle + 1);
                        if (id == cnt)
                        {
                            id = (cnt + iterationNum) % (car->maxVehicle + 1);
                        }
                    }
                    if (Port_OnlineTilePort(car) > Port_OnlineHumanPorts())   /* port: as above */
                    {
                        if (--numAIToActivate < 0)
                        {
                            Port_Log("progression: tile %u port %u: the AI budget is used up",
                                     (unsigned)(iterationNum - 1), (unsigned)car->port);   /* EXPERIMENT */
                            return curLoadingState;
                        }
                    }
                    Port_Log("progression: tile %u port %u: vehicle id %d of %u",   /* EXPERIMENT */
                             (unsigned)(iterationNum - 1), (unsigned)car->port, (int)id, (unsigned)car->maxVehicle);
                    dp = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(name, 0, id, 0), 0, 1);
                    car->vehicle = id;
                    if (dp == NULL)
                    {
                        /* EXPERIMENT (Port_BattleAI.h): the pick has no pack. Two ways that
                         * happens: `maxVehicle` is the tile's own count, which can run past the
                         * ids the world's vehicle pack list has; and the pack slots
                         * (g_MaxStreamingDataPacks[0], 8) run out before the cars do, so the 9th
                         * car of a round has no slot for its vehicle. Retail returns 8 from the
                         * loading state there, and the loading screen waits for ever. Try the
                         * tile's other ids rather than one fixed car: the first version of this
                         * took the player's own vehicle for every tile that missed, so a 16-car
                         * Battle had 8 of its 15 AI cars on the player's car. */
                        static u32 s_missed;
                        s32 num = (s32)car->maxVehicle + 1;
                        s32 tries;

                        for (tries = 1; tries <= num && dp == NULL; tries++) {
                            id = (cnt + tries * 3 + (s32)iterationNum) % (num > 0 ? num : 1);
                            if (id >= 0 && id < (s32)sizeof(s_battleCarUsed) && s_battleCarUsed[id]) {
                                continue;   /* a repeated tile's reserved car */
                            }
                            dp = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack(name, 0, id, 0), 0, 1);
                        }
                        car->vehicle = id;
                        if (dp == NULL)
                        {
                            Port_Log("progression: tile %u: no vehicle pack for any id: the loading stops there",
                                     (unsigned)(iterationNum - 1));
                            return 8;
                        }
                        if (s_missed++ == 0) {
                            Port_Log("progression: a tile's vehicle id has no pack: taking the world's other"
                                     " vehicles (id %d, tile's maxVehicle %u)", (int)id, (unsigned)car->maxVehicle);
                        }
                    }
                    SETP(car->info, DataPack_GetScript(dp, id));
                    if (id >= 0 && id < (s32)sizeof(s_battleCarUsed)) {
                        s_battleCarUsed[id] = 1;   /* taken: a later tile's fallback skips it */
                    }
                }
            }
            else
            {
                newLoadingState = 7;
            }
        }
        if (newLoadingState == 7)
        {
            SETP(WORLD()->collision, SLOT_LOAD(void *, g_worldData.collisionPack));
            Port_WorldBindCollision();   /* port: a custom world's grid, the base's materials */
            newLoadingState = 0;
            curLoadingState = 7;
            World_Init();
            World_Refresh();
        }
        return curLoadingState;
    }
    return 1;  /* asm */
}

