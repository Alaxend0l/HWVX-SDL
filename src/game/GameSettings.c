#include "common.h"
#include "Port_Online.h"
#include "Port_OnlineProtocol.h"
#include "Port_BattleAI.h"
#include "Port_Content.h"
#include "Port_BattleItems.h"
#include "Port_Saves.h"
#include "CarA.h"
#include "World.h"


GameInfo g_gameInfo[2];

/* The string fields are 4-byte handles, which can't be static initializers. */
__attribute__((constructor)) static void GameSettings_InitGameInfo(void) {
    static const char *const strings[2][5] = {
        { "Hot Wheels(TM)   Velocity X", "HotWheels.elf", "hwvx", "hwvx", "hw.ico" },
        { "Dooms Day Rescue", "SLUS_001.00", "DoomsDayRescue", "DoomsDayRescue", "ddr.ico" },
    };
    s32 i;

    for (i = 0; i < 2; i++) {
        SETP(g_gameInfo[i].name, strings[i][0]);
        SETP(g_gameInfo[i].id, strings[i][1]);
        SETP(g_gameInfo[i].title, strings[i][2]);
        SETP(g_gameInfo[i].fileName, strings[i][3]);
        SETP(g_gameInfo[i].icon, strings[i][4]);
    }
}

char g_saveFileName[11];
void GameSettings_PortAutoLoad(u32 device);
void GameSettings_PortAutoSave(void);
void GameSettings_PortNoteUnlock(s32 var, u32 arg, u32 val);
static s8 s_portUnlocked;
/* port: the save in use (autoloaded, loaded or saved last): its slot + 1
 * (slot 0 is the newest), 0: none yet. GameSettings_PortAutoSave writes it. */
static s32 s_portSaveIndex;
char g_fileNames[8][41];
u8 g_DDRsavedGameData[SAVE_FILE_SIZE(sizeof(DDRescueGameData))];
DDRescueGameData g_DDRescueGameData;
u8 g_HWsavedGameData[SAVE_FILE_SIZE(sizeof(HotWheelsGameData))];
HotWheelsGameData g_HotWheelsGameData;
GeneralGameSettings g_generalGameSettings;
CodeVariables g_codeVariables;
extern s8 g_bValidFileName[8];
extern s8 g_bRefreshMC;
extern s8 g_bRefreshMC_FileList;
extern s8 g_bRefreshMC_FileInfo;

static s8 bFirstTime = 1;
static MCP *pMCP;


static inline MCP *GameSettings_LoadMCP(void)
{
    static s8 bFirstTime = 1;
    static MCP *pMCP;
    void *pack;

    if (bFirstTime)
    {
        bFirstTime = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", 3, 0, 0), 3, 1);
        if (pack == NULL)
        {
            return NULL;
        }
        pMCP = DataPack_GetScript(pack, 0);
    }
    return pMCP;
}



/* port: the JSON save's entries past the save struct's arrays in Hot Wheels
 * save slot `slot` (Port_Content.h), NULL with the memory card or none. */
/* port: the handling the player chose (CarA_PortDriveMode). */
u8 GameSettings_PortHandling(void)
{
    const char *e = getenv("HWVX_HANDLING");   /* testing: 0 or 2 whatever the setting */

    if (e != NULL && *e != 0) {
        return (u8)atoi(e);
    }
    return g_generalGameSettings.audio.handling;
}

static const struct JsonNode *GameSettings_PortKept(u32 slot)
{
    MCP *mcp = GameSettings_LoadMCP();

    if (!Port_SavesJson() || slot >= SAVE_FILE_SLOTS || (mcp != NULL && mcp->gameType != 0))
    {
        return NULL;
    }
    return Port_SavesKept(GETP(g_gameInfo[0].fileName), (int)slot);
}

static inline u32 GameSettings_GetSaveFileChecksum(u32 device, const char *name, u32 size)
{
    extern u8 *g_pSavedGameData;
    SaveFile *data = (SaveFile *)g_pSavedGameData;
    s32 handle;

    if ((handle = File_Open(device + 0xA, name, 0, NULL)) != -1)
    {
        File_Read(handle, SAVE_FILE_SIZE(size), data);
        File_Close(handle);
        return data->checksum;
    }
    return -1;
}

void GameSetting_Init(void) {
    extern GameInfo g_gameInfo[2];
    extern s8 g_bGameSettingsInitialized;
    extern u8 *g_pGameData;
    extern u8 *g_pSavedGameData;
    u32 i;

    g_bGameSettingsInitialized = 1;
    memset(&g_codeVariables, 0, sizeof(CodeVariables));
    g_codeVariables.device = 1;
    GameSettings_SetDefaultControllerState();
    GameSettings_ResetPlayerVehicleItem();
    GameSettings_ResetGame();
    memset(&g_generalGameSettings, 0, sizeof(GeneralGameSettings));
    g_generalGameSettings.difficulty = 0;
    g_generalGameSettings.audio.speakerMode = OSGetSoundMode();
    g_generalGameSettings.audio.musicVolume = 100;
    g_generalGameSettings.audio.sfxVolume = 100;
    for (i = 1; i <= 4; i++) {
        GameSettings_ResetControllerConfig(i);
        g_generalGameSettings.controllers[i - 1].data[0] = 1;
    }
    switch (GameSettings_GetGameType()) {
    case 0:
        g_gameInfo[0].version = 0x8F0;
        g_gameInfo[0].gameDataSize = 0xF4;
        g_pGameData = (u8 *)&g_HotWheelsGameData;
        g_pSavedGameData = g_HWsavedGameData;
        memset(&g_HotWheelsGameData, 0, sizeof(HotWheelsGameData));
        /* port: cars 0-2 shipped locked behind GBA link connectivity (the
         * original unlocks them in GameSettings_GameBoyConnected); the port
         * has no GBA connectivity and none planned, so unlock them by
         * default - a fresh game/save starts with them. */
        g_HotWheelsGameData.cars[0] = 1;
        g_HotWheelsGameData.cars[1] = 1;
        g_HotWheelsGameData.cars[2] = 1;
        g_HotWheelsGameData.cars[3] = 1;
        g_HotWheelsGameData.cars[4] = 1;
        g_HotWheelsGameData.cars[5] = 1;
        g_HotWheelsGameData.items[0] = 1;
        g_HotWheelsGameData.items[1] = 1;
        g_HotWheelsGameData.items[2] = 1;
        g_HotWheelsGameData.tracks[0] = 1;
        g_HotWheelsGameData.tracks[5] = 1;
        g_HotWheelsGameData.tracks[0x13] = 1;
        g_HotWheelsGameData.tracks[0x14] = 1;
        g_HotWheelsGameData.tracks[0x15] = 1;
        g_HotWheelsGameData.tracks[0x16] = 1;
        g_HotWheelsGameData.tracks[0x1D] = 1;
        g_HotWheelsGameData.tracks[0x1E] = 1;
        g_HotWheelsGameData.tracks[0x1F] = 1;
        g_HotWheelsGameData.tracks[0x20] = 1;
        g_HotWheelsGameData.tracks[0x27] = 1;
        g_HotWheelsGameData.extras[0] = 1;
        g_HotWheelsGameData.extras[1] = 1;
        g_HotWheelsGameData.extras[4] = 1;
        /* port: the content registry (Port_Content.h) sized from the data,
         * the struct's arrays its view of the retail entries */
        Port_ContentInit();
        Port_ContentBindGameData(g_HotWheelsGameData.cars, g_HotWheelsGameData.tracks, g_HotWheelsGameData.items);
        Port_ContentFromGameData();
        break;
    case 1:
        g_gameInfo[1].version = 0xE830;
        g_gameInfo[1].gameDataSize = 0x1CDC;
        g_pGameData = (u8 *)&g_DDRescueGameData;
        g_pSavedGameData = g_DDRsavedGameData;
        memset(&g_DDRescueGameData, 0, sizeof(g_DDRescueGameData));
        g_DDRescueGameData.cars[0] = 1;
        g_DDRescueGameData.missions[0] = 1;
        GameSettings_SetCodeVariable(0x6A, 0xA, 1);
        GameSettings_SetCodeVariable(0x6B, 0xA, 1);
        break;
    }
}

void GameSettings_ResetGame(void)
{
    s32 i;

    g_codeVariables.currentRound = 1;
    for (i = 0; i < 4; i++)
    {
        g_codeVariables.playerWins[i] = 0;
        g_codeVariables.playerStuntPoints[i] = 0;
        g_codeVariables.playerKills[i] = 0;
        g_codeVariables.playerWinner[i] = 0;
    }
    g_codeVariables.roundCheckEnabled = 0;
    g_codeVariables.versusMode = 0;
    g_codeVariables.versusRoundTime = 300000;
    g_codeVariables.versusKillTarget = 10;
    g_codeVariables.versusPointTarget = 1000;
    g_codeVariables.versusNumRounds = 3;
    g_codeVariables.versusUseWins = 0;
    g_codeVariables.numCars = 3;
    g_codeVariables.itemIDMode = 1;
    g_codeVariables.vsItemRespawn = 1;
    g_codeVariables.pauseEnabled = 1;
}

void GameSettings_SetDefaultControllerState(void)
{
    s32 i;

    for (i = 0; i < 4; i++)
    {
        g_codeVariables.controllerState[i] = 1;
    }
}

void GameSettings_ResetPlayerVehicleItem(void) {
    g_codeVariables.playerVehicle[0] = -1;
    g_codeVariables.playerItem[0] = -1;
    g_codeVariables.playerVehicle[1] = -1;
    g_codeVariables.playerItem[1] = -1;
    g_codeVariables.playerVehicle[2] = -1;
    g_codeVariables.playerItem[2] = -1;
    g_codeVariables.playerVehicle[3] = -1;
    g_codeVariables.playerItem[3] = -1;
}

u8 GameSettings_GetGameType(void)
{
    MCP *mcp;

    mcp = GameSettings_GetMCP();
    if (mcp != NULL)
    {
        return mcp->gameType;
    }
    return 0;
}

MCP *GameSettings_GetMCP(void)
{
    void *pack;

    if (bFirstTime)
    {
        bFirstTime = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", 3, 0, 0), 3, 1);
        if (pack == NULL)
        {
            return NULL;
        }
        pMCP = DataPack_GetScript(pack, 0);
    }
    return pMCP;
}


void GameSettings_ResetControllerConfig(s32 player)
{
    MCP *mcp;
    void *pack;
    ControllerSettings *settings;
    u8 *src;

    if (bFirstTime)
    {
        bFirstTime = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", 3, 0, 0), 3, 1);
        if (pack == NULL)
        {
            mcp = NULL;
            goto done;
        }
        pMCP = DataPack_GetScript(pack, 0);
    }
    mcp = pMCP;
done:
    settings = GameSettings_GetControllerSettings(player);
    if (mcp == NULL || mcp->numBindings == 0)
    {
        memset(&settings->data[2], 0, 0x10);
    }
    else
    {
        src = GETP(MCP_BINDING(mcp, 0)->settings);
        memcpy(&settings->data[2], src, 0x10);
    }
}

/* port: online, human players 5 to 8 (Port_Online.c), and an offline battle's
 * AI ports past the retail four (Port_BattleAI.h): their car, item and round
 * results, which the code variables keep for ports 1-4 only. */
static s32 s_portExtraPorts[PORT_AI_MAX - RETAIL_PLAYERS][6];

static s32 *GameSettings_PortExtraPort(s32 var, u32 arg) {
    u32 k;

    if (arg <= RETAIL_PLAYERS || arg > PORT_AI_MAX) {
        return NULL;
    }
    switch (var) {
    case 0xCB: k = 0; break;
    case 0xCC: k = 1; break;
    case 0x191: k = 2; break;
    case 0x192: k = 3; break;
    case 0x193: k = 4; break;
    case 0x194: k = 5; break;
    default: return NULL;
    }
    return &s_portExtraPorts[arg - RETAIL_PLAYERS - 1][k];
}

/* port: a code variable's argument past the table it indexes (a shared level's check
 * refuses those, Port_Level.c; this is the game's own guard): logged once per variable,
 * the Get returns 0 and the Set does nothing. Every index inside the table reads and
 * writes as retail. */
static s32 GameSettings_PortBadIndex(s32 var, u32 arg, s32 set) {
    static u8 s_logged[2][0x200 / 8];

    if (var >= 0 && var < 0x200 && !(s_logged[set != 0][var >> 3] & (1 << (var & 7)))) {
        s_logged[set != 0][var >> 3] |= 1 << (var & 7);
        Port_Log("codevar: %s 0x%X with argument %u, past its table: %s", set ? "set" : "get",
                 (unsigned)var, (unsigned)arg, set ? "ignored" : "0");
    }
    return 0;
}
#define PORT_ARG_1_TO(n) (arg >= 1 && arg <= (n))   /* a 1-based port index */

/* port: [(s32)arg - 1] indexes -1 for arg 0, as the original's 32-bit address
 * arithmetic wrapped; with an unsigned index it would land 16 GB away. Now bounded:
 * arg 0 and the unchecked tables go to GameSettings_PortBadIndex. */
void GameSettings_SetCodeVariable(s32 var, u32 arg, u32 val) {
    extern s8 g_bGameSettingsInitialized;
    extern s8 g_bBlockReset;
    s32 type;
    MCP *mcp;

    if (PORT_IS_CODEVAR(var)) {   /* port: graphics settings (Port_Menu.c) */
        Port_GfxSet(var, val);
        return;
    }
    if (var == PORT_CODEVAR_HANDLING) {   /* port: Options' Handling row */
        if (g_generalGameSettings.audio.handling != (val ? 2 : 0)) {
            g_generalGameSettings.audio.handling = val ? 2 : 0;
            GameSettings_SetCodeVariable(0xCA, 0, 1);   /* changed: saved on leaving Options */
        }
        return;
    }
    if (var == PORT_CODEVAR_BATFIL) {   /* port: a Weapons row (Port_Menu.c): arg the row */
        Port_BattleItemsSetOff(Port_BattleItemsRowId(arg), val != 0);
        return;
    }
    if (var == PORT_CODEVAR_BATFIL_PAGE) {   /* port: the Weapons screen's Page row */
        Port_BattleItemsSetPage((s32)val);
        return;
    }
    {
        s32 *extra = GameSettings_PortExtraPort(var, arg);   /* port: online, ports 5-8 */

        if (extra != NULL) {
            *extra = var == 0x194 ? val != 0 : (s32)val;
            return;
        }
    }
    if (PORT_IS_TRACK_CODEVAR(var)) {   /* port: a world select's entry: its track (Port_Content.h) */
        arg = Port_ContentTrackAt((u32)(var - PORT_CODEVAR_TRACK), arg);
        var = 0x65;
    }
    GameSettings_PortNoteUnlock(var, arg, val);   /* port: autosave */

    mcp = GameSettings_LoadMCP();
    if (mcp != NULL) {
        type = mcp->gameType;
    } else {
        type = 0;
    }
    if (!g_bGameSettingsInitialized) {
        GameSetting_Init();
    }

    switch (var) {
    case 0x64:
        switch (type) {
        case 0:
            if (arg < Port_ContentCount(PORT_CONTENT_CAR)) {   /* port: was 0x21, the array */
                Port_ContentSetUnlocked(PORT_CONTENT_CAR, arg, val != 0);
            }
            break;
        case 1:
            if (arg < 0x14) {
                g_DDRescueGameData.cars[arg] = val != 0;
            }
            break;
        }
        break;
    case 0x65:
        switch (type) {
        case 0:
            if (arg < Port_ContentCount(PORT_CONTENT_TRACK)) {   /* port: was 0x39 */
                Port_ContentSetUnlocked(PORT_CONTENT_TRACK, arg, val != 0);
            }
            break;
        case 1:
            if (arg < 0xA) {
                g_DDRescueGameData.missions[arg] = val != 0;
            }
            break;
        }
        break;
    case 0x66:
        switch (type) {
        case 0:
            if (arg < Port_ContentCount(PORT_CONTENT_ITEM)) {   /* port: was 0xC */
                Port_ContentSetUnlocked(PORT_CONTENT_ITEM, arg, val != 0);
            }
            break;
        }
        break;
    case 0x68:
        switch (type) {
        case 0:
            if (arg < 5) {
                g_HotWheelsGameData.extras[arg] = val != 0;
            }
            break;
        case 1:
            if (arg < 5) {
                g_DDRescueGameData.extras[arg] = val != 0;
            }
            break;
        }
        break;
    case 0x69:
        switch (type) {
        case 0:
            g_HotWheelsGameData.cheats[9] = val != 0;
            break;
        case 1:
            g_DDRescueGameData.cheats[9] = val != 0;
            break;
        }
        break;
    case 0x6A:
        switch (type) {
        case 0:
            if (arg < 0xB) {
                g_HotWheelsGameData.cheats[arg] = val != 0;
            }
            break;
        case 1:
            if (arg < 0xB) {
                g_DDRescueGameData.cheats[arg] = val != 0;
            }
            break;
        }
        break;
    case 0x6B:
        if (arg < 0xB) {
            g_codeVariables.cheatsEnabled[arg] = val != 0;
        }
        break;
    case 0x6C:
        if (arg < 0xB) {
            g_codeVariables.cheatsEnabled[arg] = val;
        }
        break;
    case 0xC8:
        g_generalGameSettings.difficulty = val;
        break;
    case 0xC9:
        if (arg >= 1 && arg <= 10) {
            g_codeVariables.controllerState[(s32)arg - 1] = val;
        }
        break;
    case 0xCA:
        switch (type) {
        case 0:
            if (arg < 0x1E) {
                g_HotWheelsGameData.miscValues[arg] = val;
            }
            break;
        case 1:
            if (arg < 0x1E) {
                g_DDRescueGameData.miscValues[arg] = val;
            }
            break;
        }
        break;
    case 0xCB:
        if (!PORT_ARG_1_TO(4)) {   /* port: was unchecked (arg 0 indexed [-1]) */
            GameSettings_PortBadIndex(var, arg, 1);
            break;
        }
        g_codeVariables.playerVehicle[(s32)arg - 1] = val;
        if (arg - 1 == 0) {
            switch (type) {
            case 0:
                g_HotWheelsGameData.vehicle = val;
                break;
            case 1:
                g_DDRescueGameData.vehicle = val;
                break;
            }
        }
        break;
    case 0xCC:
        if (!PORT_ARG_1_TO(4)) {   /* port: was unchecked (arg 0 indexed [-1]) */
            GameSettings_PortBadIndex(var, arg, 1);
            break;
        }
        g_codeVariables.playerItem[(s32)arg - 1] = val;
        if (arg - 1 == 0) {
            switch (type) {
            case 0:
                g_HotWheelsGameData.item = val;
                break;
            case 1:
                g_DDRescueGameData.item = val;
                break;
            }
        }
        break;
    case 0xCE:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 1)) {   /* port: arg 0 indexed [-1] */
            g_generalGameSettings.controllers[(s32)arg - 1].data[1] = val;
            GameSettings_ApplyDefaultGameData();
        }
        break;
    case 0xD1:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 1)) {   /* port: arg 0 indexed [-1] */
            g_generalGameSettings.controllers[(s32)arg - 1].data[0] = val;
            GameSettings_ApplyDefaultGameData();
            if (val) {
                Input_SetForceFeedbackActive(arg - 1, 1);
                Input_SetForceFeedback(arg - 1, 0, 1.0f, 5.0f);
            }
        }
        break;
    case 0xCF:
        if (val > 100) {
            val = 100;
        }
        g_generalGameSettings.audio.musicVolume = val;
        GameSettings_ApplyDefaultGameData();
        break;
    case 0xD0:
        if (val > 100) {
            val = 100;
        }
        g_generalGameSettings.audio.sfxVolume = val;
        GameSettings_ApplyDefaultGameData();
        break;
    case 0xD6:
        if (val > 100) {
            val = 100;
        }
        g_generalGameSettings.audio.speakerMode = val;
        GameSettings_ApplyDefaultGameData();
        break;
    case 0xD5:
        g_codeVariables.pauseInput = val;
        break;
    case 0x12C:
        g_codeVariables.roundCheckEnabled = val != 0;
        break;
    case 0x12D:
        g_codeVariables.versusMode = val;
        break;
    case 0x12E:
        g_codeVariables.versusRoundTime = val * 300000;
        break;
    case 0x12F:
        g_codeVariables.versusKillTarget = val;
        break;
    case 0x130:
        g_codeVariables.versusPointTarget = val * 1000;
        break;
    case 0x131:
        g_codeVariables.versusNumRounds = val;
        break;
    case 0x132:
        g_codeVariables.versusUseWins = val != 0;
        break;
    case 0x133:
        g_codeVariables.numCars = val;
        break;
    case 0x134:
        g_codeVariables.itemIDMode = val;
        break;
    case 0x136:
        g_codeVariables.vsItemRespawn = val != 0;
        break;
    case 0x190:
        g_codeVariables.currentRound = val;
        break;
    case 0x191:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 1)) {   /* port: arg 0 indexed [-1] */
            g_codeVariables.playerWins[(s32)arg - 1] = val;
        }
        break;
    case 0x192:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 1)) {   /* port: arg 0 indexed [-1] */
            g_codeVariables.playerStuntPoints[(s32)arg - 1] = val;
        }
        break;
    case 0x193:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 1)) {   /* port: arg 0 indexed [-1] */
            g_codeVariables.playerKills[(s32)arg - 1] = val;
        }
        break;
    case 0x194:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 1)) {   /* port: arg 0 indexed [-1] */
            g_codeVariables.playerWinner[(s32)arg - 1] = val != 0;
        }
        break;
    case 0x197:
        g_codeVariables.roundsComplete = val != 0;
        break;
    case 0x135:
        g_codeVariables.jettisonWildCards = val != 0;
        break;
    case 0x198:
        g_codeVariables.demoMode = val != 0;
        break;
    case 0x1F7:
        g_codeVariables.device = val;  /* port: a slot number, not a pointer */
        break;
    case 0x1F8:
        g_codeVariables.fileIndex = val;
        GameSettings_DetermineIfOverwritingFile();
        break;
    case 0x1FE:
        g_codeVariables.blockReset = val != 0;
        g_bBlockReset = g_codeVariables.blockReset;
        break;
    case 0x19B:
        g_codeVariables.pauseEnabled = val != 0;
        break;
    case 0x19C:
        if (arg < 0x1E) {
            g_codeVariables.scriptVars[arg] = val;
        }
        break;
    }
}
/* port: [(s32)arg - 1] indexes -1 for arg 0, as the original's 32-bit address
 * arithmetic wrapped; with an unsigned index it would land 16 GB away. Now bounded:
 * arg 0 and the unchecked tables go to GameSettings_PortBadIndex. */
u32 GameSettings_GetCodeVariable(s32 var, u32 arg) {
    extern s8 g_bGameSettingsInitialized;
    static s8 bFirstTime = 1;
    static MCP *pMCP;
    s32 type;
    MCP *mcp;
    void *pack;
    u32 i;
    u8 count;
    Player *player;
    s32 plugged;
    s32 port;
    s32 n;
    s32 device;
    s32 status;
    World *world;

    if (PORT_IS_CODEVAR(var)) {   /* port: graphics settings (Port_Menu.c) */
        return Port_GfxGet(var);
    }
    if (var == PORT_CODEVAR_HANDLING) {
        return g_generalGameSettings.audio.handling == 2;
    }
    if (var == PORT_CODEVAR_BATFIL) {   /* port: a Weapons row (Port_Menu.c): arg the row */
        return Port_BattleItemsIsOff(Port_BattleItemsRowId(arg));
    }
    if (var == PORT_CODEVAR_BATFIL_PAGE) {   /* port: the Weapons screen's Page row */
        return (u32)Port_BattleItemsPage();
    }
    if (var != 0xCB && GameSettings_PortExtraPort(var, arg) != NULL) {   /* port: online, ports 5-8 */
        return (u32)*GameSettings_PortExtraPort(var, arg);
    }
    if (PORT_IS_TRACK_CODEVAR(var)) {   /* port: a world select's entry: its track (Port_Content.h) */
        arg = Port_ContentTrackAt((u32)(var - PORT_CODEVAR_TRACK), arg);
        var = 0x65;
    }
    if (bFirstTime) {
        bFirstTime = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", 3, 0, 0), 3, 1);
        if (pack == NULL) {
            mcp = NULL;
            goto done;
        }
        pMCP = DataPack_GetScript(pack, 0);
    }
    mcp = pMCP;
done:
    if (mcp != NULL) {
        type = mcp->gameType;
    } else {
        type = 0;
    }
    if (!g_bGameSettingsInitialized) {
        GameSetting_Init();
    }

    switch (var) {
    case 0x64:
        /* port: online, all cars, worlds and weapons are open in the menus (Port_Online.c);
         * a level's scripts get the player's real progress, as Joyride's intro reports it */
        if (GameSettings_IsCheatEnabled(1) || (Port_OnlineActive() && StateManager_CurrState() != 5)) {
            return type == 0 && Port_ContentReserved(PORT_CONTENT_CAR, arg) ? 0 : 1;   /* port: not a reserved number's "?" */
        }
        switch (type) {
        case 0:
            if (arg < Port_ContentCount(PORT_CONTENT_CAR)) {   /* port: was 0x21, the array */
                return Port_ContentUnlocked(PORT_CONTENT_CAR, arg);
            }
            break;
        case 1:
            if (arg < 0x14) {
                return g_DDRescueGameData.cars[arg];
            }
            break;
        }
        break;
    case 0x65:
        if (GameSettings_IsCheatEnabled(3) || (Port_OnlineActive() && StateManager_CurrState() != 5)) {   /* port: as for cars */
            return type == 0 && Port_ContentReserved(PORT_CONTENT_TRACK, arg) ? 0 : 1;   /* port: not a reserved number's "?" */
        }
        switch (type) {
        case 0:
            if (arg < Port_ContentCount(PORT_CONTENT_TRACK)) {   /* port: was 0x39 */
                return Port_ContentUnlocked(PORT_CONTENT_TRACK, arg);
            }
            break;
        case 1:
            if (arg < 0xA) {
                return g_DDRescueGameData.missions[arg];
            }
            break;
        }
        break;
    case 0x66:
        if (GameSettings_IsCheatEnabled(2) || (Port_OnlineActive() && StateManager_CurrState() != 5)) {   /* port: as for cars */
            return type == 0 && Port_ContentReserved(PORT_CONTENT_ITEM, arg) ? 0 : 1;   /* port: not a reserved number's "?" */
        }
        switch (type) {
        case 0:
            if (arg < Port_ContentCount(PORT_CONTENT_ITEM)) {   /* port: was 0xC */
                return Port_ContentUnlocked(PORT_CONTENT_ITEM, arg);
            }
            break;
        }
        break;
    case 0x68:
        if (GameSettings_IsCheatEnabled(4)) {
            return 1;
        }
        switch (type) {
        case 0:
            if (arg < 5) {
                return g_HotWheelsGameData.extras[arg];
            }
            break;
        case 1:
            if (arg < 5) {
                return g_DDRescueGameData.extras[arg];
            }
            break;
        }
        break;
    case 0x69:
        return GameSettings_IsCheatEnabled(9);
    case 0x6A:
        if (arg >= 0xB) {   /* port: was unchecked; the cheats are 11 */
            return GameSettings_PortBadIndex(var, arg, 0);
        }
        switch (type) {
        case 0:
            return g_HotWheelsGameData.cheats[arg] || g_HotWheelsGameData.cheats[10];
        case 1:
            return g_DDRescueGameData.cheats[arg] || g_DDRescueGameData.cheats[10];
        }
        break;
    case 0x6B:
        if (arg >= sizeof(g_codeVariables.cheatsEnabled)) {   /* port: was unchecked */
            return GameSettings_PortBadIndex(var, arg, 0);
        }
        return GameSettings_IsCheatEnabled(arg);
    case 0x6C:
        if (arg >= sizeof(g_codeVariables.cheatsEnabled)) {   /* port: was unchecked */
            return GameSettings_PortBadIndex(var, arg, 0);
        }
        return g_codeVariables.cheatsEnabled[arg];
    case 0xC8:
        return g_generalGameSettings.difficulty;
    case 0xC9:
        if (!PORT_ARG_1_TO(10)) {   /* port: was unchecked; the Set takes 1-10 */
            return GameSettings_PortBadIndex(var, arg, 0);
        }
        if ((1 << (arg - 1)) & Input_GetContollersPluggedIn()) {
            return g_codeVariables.controllerState[(s32)arg - 1];
        }
        g_codeVariables.playerVehicle[(s32)arg - 1] = -1;
        g_codeVariables.controllerState[(s32)arg - 1] = 1;
        return 0;
    case 0xCA:
        switch (type) {
        case 0:
            if (arg < 0x1E) {
                return g_HotWheelsGameData.miscValues[arg];
            }
            break;
        case 1:
            if (arg < 0x1E) {
                return g_DDRescueGameData.miscValues[arg];
            }
            break;
        }
        break;
    case 0xCB:
        if (StateManager_CurrState() == 5) {
            u8 numPlayers = PlayerManager_PlayerCount();
            u32 index;

            for (index = 0; index < numPlayers; index++) {
                player = PlayerManager_GetPlayerByIndex(index);
                if (player->port == arg && GETP(player->tileCar) != NULL) {
                    return GETP(player->tileCar)->vehicle;
                }
            }
        }
        if (arg == 1 && g_codeVariables.versusMode == 0) {
            switch (type) {
            case 0:
                return g_HotWheelsGameData.vehicle;
            case 1:
                return g_DDRescueGameData.vehicle;
            }
            break;
        }
        if (GameSettings_PortExtraPort(var, arg) != NULL) {   /* port: online, ports 5-8 */
            return (u32)*GameSettings_PortExtraPort(var, arg);
        }
        if (!PORT_ARG_1_TO(4)) {   /* port: was unchecked (arg 0 indexed [-1]) */
            return GameSettings_PortBadIndex(var, arg, 0);
        }
        return g_codeVariables.playerVehicle[(s32)arg - 1];
    case 0xCC:
        if (!PORT_ARG_1_TO(4)) {   /* port: was unchecked (arg 0 indexed [-1]) */
            return GameSettings_PortBadIndex(var, arg, 0);
        }
        return g_codeVariables.playerItem[(s32)arg - 1];
    case 0xCD:
        n = 0;
        for (port = 0; port < 4; port++) {
            if (g_codeVariables.playerVehicle[port] != -1) {
                n++;
            }
        }
        return n;
    case 0xCE:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 0)) {   /* port: arg 0 indexed [-1] */
            return g_generalGameSettings.controllers[(s32)arg - 1].data[1];
        }
        return 0;
    case 0xD1:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 0)) {   /* port: arg 0 indexed [-1] */
            return (s8)g_generalGameSettings.controllers[(s32)arg - 1].data[0];
        }
        return 0;
    case 0xD2:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 0)) {   /* port: arg 0 indexed [-1] */
            return g_codeVariables.playerVehicle[(s32)arg - 1] != -1;
        }
        return 0;
    case 0xCF:
        return g_generalGameSettings.audio.musicVolume;
    case 0xD0:
        return g_generalGameSettings.audio.sfxVolume;
    case 0xD6:
        return g_generalGameSettings.audio.speakerMode;
    case 0xD3:
        plugged = Input_GetContollersPluggedIn();
        n = 0;
        for (port = 0; port < 4; port++) {
            if ((1 << port) & plugged) {
                n++;
            }
        }
        return n;
    case 0xD4:
        plugged = Input_GetContollersPluggedIn();
        count = PlayerManager_PlayerHumanCount();
        for (i = 0; i < count; i++) {
            port = ((Player *)PlayerManager_GetHumanPlayerByIndex(i))->device;
            if (!(plugged & (1 << port))) {
                return port + 1;
            }
        }
        return 0;
    case 0x19A:
        world = GETP(g_worldData.world);
        if (world != NULL) {
            n = 0;
            /* objectives in mode 0x17 */
            for (port = 0; port < world->numObjectives; port++) {
                if (GETP(GETP(world->objectives)[port].info)->mode == 0x17) {
                    n++;
                }
            }
            return n;
        }
        break;
    case 0xD5:
        return g_codeVariables.pauseInput;
    case 0x12C:
        return g_codeVariables.roundCheckEnabled;
    case 0x12D:
        return g_codeVariables.versusMode;
    case 0x12E:
        return g_codeVariables.versusRoundTime;
    case 0x12F:
        return g_codeVariables.versusKillTarget;
    case 0x130:
        return g_codeVariables.versusPointTarget;
    case 0x131:
        return g_codeVariables.versusNumRounds;
    case 0x132:
        return g_codeVariables.versusUseWins;
    case 0x133:
        return g_codeVariables.numCars;
    case 0x134:
        return g_codeVariables.itemIDMode;
    case 0x136:
        return g_codeVariables.vsItemRespawn;
    case 0x135:
        return g_codeVariables.jettisonWildCards;
    case 0x190:
        return g_codeVariables.currentRound;
    case 0x191:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 0)) {   /* port: arg 0 indexed [-1] */
            return g_codeVariables.playerWins[(s32)arg - 1];
        }
        break;
    case 0x192:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 0)) {   /* port: arg 0 indexed [-1] */
            return g_codeVariables.playerStuntPoints[(s32)arg - 1];
        }
        break;
    case 0x193:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 0)) {   /* port: arg 0 indexed [-1] */
            return g_codeVariables.playerKills[(s32)arg - 1];
        }
        break;
    case 0x194:
        if (PORT_ARG_1_TO(4) || GameSettings_PortBadIndex(var, arg, 0)) {   /* port: arg 0 indexed [-1] */
            return g_codeVariables.playerWinner[(s32)arg - 1];
        }
        break;
    case 0x195:
        switch (type) {
        case 0:
            if (GameSettings_IsCheatEnabled(3)) {
                return 0xD;
            }
            for (n = 0x12; n > 4; n--) {   /* the missions, tracks 5-18 */
                if (Port_ContentUnlocked(PORT_CONTENT_TRACK, n)) {
                    return n - 5;
                }
            }
            break;
        }
        break;
    case 0x199:
        switch (type) {
        case 0:
            if (GameSettings_IsCheatEnabled(3)) {
                return 0x11;
            }
            for (n = 0x38; n > 0x26; n--) {   /* the challenges, tracks 39-56 */
                if (Port_ContentUnlocked(PORT_CONTENT_TRACK, n)) {
                    return n - 0x27;
                }
            }
            break;
        case 1:
            break;
        }
        break;
    case 0x196:
        count = PlayerManager_PlayerCount();
        for (i = 0; i < count; i++) {
            player = PlayerManager_GetPlayerByIndex(i);
            if (player->port == arg) {
                if (Player_IsHuman(player)) {
                    return player->port;
                }
                return 5;
            }
        }
        return 0;
    case 0x197:
        return g_codeVariables.roundsComplete;
    case 0x198:
        return g_codeVariables.demoMode;
    case 0x1F4:
        return GameSettings_GetDefaultMemoryCardStatus(&device, 0);
    case 0x1F5:
        GameSettings_GetDefaultMemoryCardStatus(&status, 0);
        return status;
    case 0x1F6:
        return GameSettings_GetMemoryCardStatus(arg, 0);
    case 0x1F7:
        return g_codeVariables.device;
    case 0x1F8:
        return g_codeVariables.fileIndex;
    case 0x1F9:
        return g_codeVariables.mcResults[0];
    case 0x1FA:
        return g_codeVariables.mcResults[1];
    case 0x1FB:
        return g_codeVariables.bOverwritingFile;
    case 0x1FC:
        return g_codeVariables.currentMission;
    case 0x1FD:
        return g_codeVariables.mcResults[2];
    case 0x1FE:
        return g_codeVariables.blockReset;
    case 0x258:
        /* the platform the interfaces test (HW_IPack's title shows its
         * "Maximum Justice" subtitle on 1): GameCube 2, PS2 1, PC 0 (its
         * GameSettings_GetCodeVariable, 0x42A680, has no case for it; the
         * PC's One Player, Extras and options screens show their selection
         * highlight only on 0). port: each release's value with its data */
        return Port_DataRelease() == PORT_DATA_PS2 ? 1 : Port_DataRelease() == PORT_DATA_PC ? 0 : 2;
    case 0x259:
        return 1;
    case 0x19B:
        return g_codeVariables.pauseEnabled;
    case 0x19C:
        if (arg < 0x1E) {
            return g_codeVariables.scriptVars[arg];
        }
        break;
    }
    return 0;
}
void GameSettings_GameBoyConnected(void) {
    MCP *mcp;
    void *pack;
    s32 state;

    if (bFirstTime) {
        bFirstTime = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", 3, 0, 0), 3, 1);
        if (pack == NULL) {
            mcp = NULL;
            goto done;
        }
        pMCP = DataPack_GetScript(pack, 0);
    }
    mcp = pMCP;
done:
    if (mcp != NULL) {
        state = mcp->gameType;
    } else {
        state = 0;
    }
    switch (state) {
    case 0:
        Port_ContentSetUnlocked(PORT_CONTENT_CAR, 0, 1);
        Port_ContentSetUnlocked(PORT_CONTENT_CAR, 1, 1);
        Port_ContentSetUnlocked(PORT_CONTENT_CAR, 2, 1);
        break;
    case 1:
        break;
    }
}

s32 GameSettings_GetDifficulty(void) {
    return g_generalGameSettings.difficulty;
}

u8 GameSettings_GetNumOfPlayers(void) {
    /* port: online, those playing on this machine: the others' cars are human
     * players too, but share no screen with this one (Port_Online.c) */
    return Port_OnlineActive() ? 1 : PlayerManager_PlayerHumanCount();
}

s8 GameSettings_IsCheatEnabled(s32 cheat) {
    static s8 bFirstTime = 1;
    static MCP *pMCP;
    MCP *mcp;
    void *pack;
    s32 type;
    s8 *cheats;
    u32 i;
    u8 result;

    if (Port_AllCheats()) {
        return 1;
    }
    if (bFirstTime) {
        bFirstTime = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", 3, 0, 0), 3, 1);
        if (pack == NULL) {
            mcp = NULL;
            goto done;
        }
        pMCP = DataPack_GetScript(pack, 0);
    }
    mcp = pMCP;
done:
    if (mcp != NULL) {
        type = mcp->gameType;
    } else {
        type = 0;
    }
    switch (type) {
    case 0:
        cheats = g_HotWheelsGameData.cheats;
        break;
    case 1:
        cheats = g_DDRescueGameData.cheats;
        break;
    }
    if (cheat == 9) {
        for (i = 0; i < 11; i++) {
            if (i != 9 && cheats[i]) {
                return 1;
            }
        }
        if (i == 11) {
            return 0;
        }
    }
    if (((u32)(cheat - 1) <= 2 || cheat == 4) && cheats[10] && g_codeVariables.cheatsEnabled[10]) {
        return 1;
    }
    if ((u32)cheat >= sizeof(g_codeVariables.cheatsEnabled)) {   /* port: was unchecked */
        return GameSettings_PortBadIndex(0x6B, (u32)cheat, 0);
    }
    result = 0;
    if ((cheats[10] || cheats != NULL) && g_codeVariables.cheatsEnabled[cheat]) {
        result = 1;
    }
    return result;
}

ControllerSettings *GameSettings_GetControllerSettings(s32 player) {
    return &g_generalGameSettings.controllers[player - 1];
}

void GameSettings_GetGameInfo(void *info) {
    extern GameInfo g_gameInfo[2];
    static s8 bFirstTime = 1;
    static MCP *pMCP;
    MCP *mcp;
    void *pack;

    if (bFirstTime) {
        bFirstTime = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", 3, 0, 0), 3, 1);
        if (pack == NULL) {
            mcp = NULL;
            goto done;
        }
        pMCP = DataPack_GetScript(pack, 0);
    }
    mcp = pMCP;
done:
    if (mcp != NULL) {
        SETP(((GameInfo *)info)->name, GETP(g_gameInfo[mcp->gameType].name));
        SETP(((GameInfo *)info)->id, GETP(g_gameInfo[mcp->gameType].id));
        SETP(((GameInfo *)info)->title, GETP(g_gameInfo[mcp->gameType].title));
        SETP(((GameInfo *)info)->fileName, GETP(g_gameInfo[mcp->gameType].fileName));
        SETP(((GameInfo *)info)->icon, GETP(g_gameInfo[mcp->gameType].icon));
        ((GameInfo *)info)->version = g_gameInfo[mcp->gameType].version;
        ((GameInfo *)info)->gameDataSize = g_gameInfo[mcp->gameType].gameDataSize;
    } else {
        SETP(((GameInfo *)info)->name, "BrainCore Engine");
        SETP(((GameInfo *)info)->id, "SLUS_001.00");
        SETP(((GameInfo *)info)->title, "SavesFolder");
        SETP(((GameInfo *)info)->fileName, "saveFile");
        SETP(((GameInfo *)info)->icon, "mm.ico");
        ((GameInfo *)info)->version = 0;
        ((GameInfo *)info)->gameDataSize = 0;
    }
}

AudioSettings *GameSettings_GetAudioSettings(void) {
    return &g_generalGameSettings.audio;
}

void GameSettings_ApplyDefaultGameData(void)
{
    SetPlayerControls();
    SetMusicGVol((u32)((f32)(g_generalGameSettings.audio.musicVolume * 0x7FFF) / 100.0f));
    SetSFXVol((u32)((f32)(g_generalGameSettings.audio.sfxVolume * 0x7FFF) / 100.0f));
    SetSpeakerMode(g_generalGameSettings.audio.speakerMode);
    OSSetSoundMode(g_generalGameSettings.audio.speakerMode);
}

void GameSettings_GetLoadedProgression(s32 *arg0, s32 *arg1)
{
    MCP *mcp;
    void *pack;
    s32 state;

    if (bFirstTime)
    {
        bFirstTime = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", 3, 0, 0), 3, 1);
        if (pack == NULL)
        {
            mcp = NULL;
            goto done;
        }
        pMCP = DataPack_GetScript(pack, 0);
    }
    mcp = pMCP;
done:
    if (mcp != NULL)
    {
        state = mcp->gameType;
    }
    else
    {
        state = 0;
    }
    switch (state)
    {
    case 0:
        *arg0 = 0;
        *arg1 = 0;
        break;
    case 1:
        *arg0 = g_DDRescueGameData.progressionID;
        *arg1 = g_DDRescueGameData.progression;
        GameSettings_SetCodeVariable(0xcb, 1, g_DDRescueGameData.vehicle);
        break;
    }
}

void GameSettings_RestorePlayerStats(void) {
    static s8 bFirstTime = 1;
    static MCP *pMCP;
    MCP *mcp;
    void *pack;
    s32 state;

    if (bFirstTime) {
        bFirstTime = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", 3, 0, 0), 3, 1);
        if (pack == NULL) {
            mcp = NULL;
            goto done;
        }
        pMCP = DataPack_GetScript(pack, 0);
    }
    mcp = pMCP;
done:
    if (mcp != NULL) {
        state = mcp->gameType;
    } else {
        state = 0;
    }
    switch (state) {
    case 0:
        break;
    case 1:
        if (g_DDRescueGameData.bValid && PlayerManager_PlayerHumanCount() == 1) {
            memcpy(&((Player *)PlayerManager_GetHumanPlayerByIndex(0))->pad70, g_DDRescueGameData.playerStats, sizeof(g_DDRescueGameData.playerStats));
        }
        break;
    }
}

void GameSettings_GatherGameData(void) {
    static s8 bFirstTime = 1;
    static MCP *pMCP;
    MCP *mcp;
    void *pack;
    s32 state;
    World *world;
    QuadContents *contents;
    CarA *car;
    u32 i;
    u32 j;
    u32 nTriggers;
    u32 nSwitches;

    nTriggers = 0;
    nSwitches = 0;
    if (bFirstTime) {
        bFirstTime = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", 3, 0, 0), 3, 1);
        if (pack == NULL) {
            mcp = NULL;
            goto done;
        }
        pMCP = DataPack_GetScript(pack, 0);
    }
    mcp = pMCP;
done:
    if (mcp != NULL) {
        state = mcp->gameType;
    } else {
        state = 0;
    }
    switch (state) {
    case 0:
        break;
    case 1:
        StateProgressionManager_GetProgressionID(&g_DDRescueGameData.progressionID, &g_DDRescueGameData.progression);
        g_DDRescueGameData.bValid = g_codeVariables.blockReset;
        if (!g_DDRescueGameData.bValid) {
            g_DDRescueGameData.progression++;
            break;
        }
        if (PlayerManager_PlayerHumanCount() == 1) {
            memcpy(g_DDRescueGameData.playerStats, &((Player *)PlayerManager_GetHumanPlayerByIndex(0))->pad70, sizeof(g_DDRescueGameData.playerStats));
        }
        Trigger_SaveActions(g_DDRescueGameData.actions, 500);
        world = GETP(g_worldData.world);
        for (i = 0; i < world->numTimers && i < DDR_MAX_TIMERS; i++) {
            WorldTimer *timer = GETP(GETP(world->timers)[i]);
            g_DDRescueGameData.timerTime[i] = timer->time;
            g_DDRescueGameData.timerMode[i][0] = GETP(timer->mode)->mode;
            g_DDRescueGameData.timerMode[i][1] = GETP(timer->mode)->type;
        }
        world = GETP(g_worldData.world);
        for (i = 0; i < world->numVariables && i < DDR_MAX_VARIABLES; i++) {
            WorldVariable *var = GETP(GETP(world->variables)[i]);
            g_DDRescueGameData.variableValue[i] = var->value;
            if (GETP(var->mode) != NULL) {
                g_DDRescueGameData.variableMode[i][0] = GETP(var->mode)[0];
                g_DDRescueGameData.variableMode[i][1] = GETP(var->mode)[1];
            }
        }
        world = GETP(g_worldData.world);
        for (i = 0; i < world->numTileCreatures && i < DDR_MAX_CREATURES; i++) {
            g_DDRescueGameData.creatureMode[i] = GETP(world->tileCreatures)[i].mode;
        }
        world = GETP(g_worldData.world);
        for (i = 0; i < world->numQuads; i++) {
            contents = GETP(GETP(world->quads)[i].contents);
            for (j = 0; j < contents->numItems && nTriggers < DDR_MAX_ITEMS; j++) {
                g_DDRescueGameData.itemMode[nTriggers++] = GETP(contents->items)[j].mode;
            }
            for (j = 0; j < contents->numInstances && nSwitches < DDR_MAX_INSTANCES; j++) {
                g_DDRescueGameData.instanceMode[nSwitches++] = GETP(contents->instances)[j].mode;
            }
        }
        for (i = 0; i < world->numTilePaths && i < DDR_MAX_PATHS; i++) {
            g_DDRescueGameData.pathEnabled[i] = GETP(world->tilePaths)[i].enabled;
        }
        world = GETP(g_worldData.world);
        for (i = 0; i < world->numTileCars && i < DDR_MAX_CARS; i++) {
            TileCar *tile = &GETP(world->tileCars)[i];
            g_DDRescueGameData.carMode[i] = tile->mode;
            car = GETP(tile->car);
            if (car != NULL) {
                g_DDRescueGameData.carPos[i][0] = car->base.pos.x;
                g_DDRescueGameData.carPos[i][1] = car->base.pos.y;
                g_DDRescueGameData.carPos[i][2] = car->base.pos.z;
                g_DDRescueGameData.carHealth[i] = (f32)car->base.health / (f32)GETP(GETP(car->vehicleIface)->collider)->maxHealth;
                g_DDRescueGameData.carSpawned[i] = 1;
            } else {
                g_DDRescueGameData.carPos[i][0] = tile->pos.x;
                g_DDRescueGameData.carPos[i][1] = tile->pos.y;
                g_DDRescueGameData.carPos[i][2] = tile->pos.z;
                g_DDRescueGameData.carHealth[i] = tile->health;
                g_DDRescueGameData.carSpawned[i] = 0;
            }
        }
        g_DDRescueGameData.item = 0;
        g_DDRescueGameData.vehicle = g_codeVariables.playerVehicle[0];
        break;
    }
    g_codeVariables.blockReset = 0;
}

void GameSettings_RestoreGameData(void) {
    static s8 bFirstTime = 1;
    static MCP *pMCP;
    MCP *mcp;
    void *pack;
    s32 state;
    World *world;
    QuadContents *contents;
    u32 i;
    u32 j;
    u32 nTriggers;
    u32 nSwitches;

    nTriggers = 0;
    nSwitches = 0;
    if (bFirstTime) {
        bFirstTime = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", 3, 0, 0), 3, 1);
        if (pack == NULL) {
            mcp = NULL;
            goto done;
        }
        pMCP = DataPack_GetScript(pack, 0);
    }
    mcp = pMCP;
done:
    if (mcp != NULL) {
        state = mcp->gameType;
    } else {
        state = 0;
    }
    switch (state) {
    case 0:
        break;
    case 1:
        if (g_DDRescueGameData.bValid) {
            Trigger_RestoreActions(g_DDRescueGameData.actions, 500);
            world = GETP(g_worldData.world);
            for (i = 0; i < world->numTimers && i < DDR_MAX_TIMERS; i++) {
                WorldTimer *timer = GETP(GETP(world->timers)[i]);
                timer->time = g_DDRescueGameData.timerTime[i];
                GETP(timer->mode)->mode = g_DDRescueGameData.timerMode[i][0];
                GETP(timer->mode)->type = g_DDRescueGameData.timerMode[i][1];
            }
            for (i = 0; i < world->numVariables && i < DDR_MAX_VARIABLES; i++) {
                WorldVariable *var = GETP(GETP(world->variables)[i]);
                var->value = g_DDRescueGameData.variableValue[i];
                if (GETP(var->mode) != NULL) {
                    GETP(var->mode)[0] = g_DDRescueGameData.variableMode[i][0];
                    GETP(var->mode)[1] = g_DDRescueGameData.variableMode[i][1];
                }
            }
            for (i = 0; i < world->numTileCreatures && i < DDR_MAX_CREATURES; i++) {
                GETP(world->tileCreatures)[i].mode = g_DDRescueGameData.creatureMode[i];
            }
            for (i = 0; i < world->numQuads; i++) {
                contents = GETP(GETP(world->quads)[i].contents);
                for (j = 0; j < contents->numItems && nTriggers < DDR_MAX_ITEMS; j++) {
                    GETP(contents->items)[j].mode = g_DDRescueGameData.itemMode[nTriggers++];
                }
                for (j = 0; j < contents->numInstances && nSwitches < DDR_MAX_INSTANCES; j++) {
                    GETP(contents->instances)[j].mode = g_DDRescueGameData.instanceMode[nSwitches++];
                }
            }
            for (i = 0; i < world->numTilePaths && i < DDR_MAX_PATHS; i++) {
                GETP(world->tilePaths)[i].enabled = g_DDRescueGameData.pathEnabled[i];
            }
            for (i = 0; i < world->numTileCars && i < DDR_MAX_CARS; i++) {
                TileCar *tile = &GETP(world->tileCars)[i];
                tile->mode = g_DDRescueGameData.carMode[i];
                tile->pos.x = g_DDRescueGameData.carPos[i][0];
                tile->pos.y = g_DDRescueGameData.carPos[i][1];
                tile->pos.z = g_DDRescueGameData.carPos[i][2];
                tile->health = g_DDRescueGameData.carHealth[i];
                tile->spawned = g_DDRescueGameData.carSpawned[i];
            }
            g_codeVariables.playerItem[0] = g_DDRescueGameData.item;
            g_codeVariables.playerVehicle[0] = g_DDRescueGameData.vehicle;
        }
        break;
    }
}


s32 GameSettings_LoadDefaultMemoryCardData(void) {
    extern u8 *g_pSavedGameData;
    s32 device;
    s32 status;
    s32 handle;
    s8 ok;
    SaveFile *data;
    u32 version;
    u32 size;
    GameInfo info;
    MCP *mcp;

    status = GameSettings_GetDefaultMemoryCardStatus(&device, 1);
    if (status != 1 && status != 0) {
        return 0;
    }
    device--;
    mcp = GameSettings_LoadMCP();
    if (mcp != NULL) {
        SETP(info.fileName, GETP(g_gameInfo[mcp->gameType].fileName));
        version = g_gameInfo[mcp->gameType].version;
        size = g_gameInfo[mcp->gameType].gameDataSize;
    } else {
        SETP(info.fileName, "saveFile");
        info.version = 0;
        version = info.version;
        size = version;
    }
    data = (SaveFile *)g_pSavedGameData;
    ok = 0;
    if ((handle = File_Open(device + 0xB, GETP(info.fileName), 0, NULL)) != -1) {
        File_Read(handle, SAVE_FILE_SIZE(size), data);
        if (data->magic == SAVE_FILE_MAGIC && data->version == version &&
            data->checksum == FileManager_GetChecksum(version, (u8 *)&data->settings)) {
            ok = 1;
        }
        File_Close(handle);
    }
    if (!ok) {
        return 0;
    }
    memcpy(&g_generalGameSettings, &((SaveFile *)g_pSavedGameData)->settings, sizeof(GeneralGameSettings));
    GameSettings_ApplyDefaultGameData();
    GameSettings_PortAutoLoad(device + 1);   /* port */
    return 1;
}

/* port: at startup, load the most recent save (the game keeps saves newest
 * first: GameSettings_SaveGame puts a save in slot 0), as the PC version
 * does; Load Game in the menu still picks another. Once, after the saved
 * settings are loaded (GameSettings_LoadDefaultMemoryCardData). The loaded
 * game data is applied when gameplay starts (GameSettings_RestoreGameData). */
void GameSettings_PortAutoLoad(u32 device) {
    static s8 done;

    if (done) {
        return;
    }
    done = 1;
    if (Port_ResetSave()) {
        /* --reset-save: keep the default game data from GameSetting_Init
         * instead of loading the newest save; the save file itself is
         * untouched, it just is not autoloaded. */
        Port_Log("reset-save: default game data, no autoload");
        return;
    }
    if (!g_generalGameSettings.slots[0].valid) {
        return;
    }
    g_codeVariables.device = device;
    g_codeVariables.fileIndex = 1;
    if (GameSettings_LoadGame()) {
        strncpy(g_saveFileName, g_generalGameSettings.slots[0].name, sizeof(g_saveFileName) - 1);
        Port_Log("autoload: save \"%s\"", g_saveFileName);
    }
}


s32 GameSettings_GetDefaultMemoryCardStatus(s32 *device, s8 bForce)
{
    static u32 s_updateCntr = 10;
    static s32 s_curStatus;
    static s32 s_curDevice;
    s32 status1;
    s32 status2;

    if (++s_updateCntr < 10 && !bForce && !g_bRefreshMC)
    {
        *device = s_curDevice;
        return s_curStatus;
    }
    s_updateCntr = 0;
    s_curStatus = 2;
    g_bRefreshMC = 0;
    status1 = GameSettings_GetMemoryCardStatus(1, 1);
    status2 = GameSettings_GetMemoryCardStatus(2, 1);
    if (status1 == 1 || status1 == 0)
    {
        s_curStatus = status1;
        s_curDevice = 1;
    }
    else if (status1 == 2 && status2 != 2)
    {
        s_curStatus = status2;
        s_curDevice = 2;
    }
    else
    {
        s_curStatus = status1;
        s_curDevice = 1;
    }
    *device = s_curDevice;
    return s_curStatus;
}




s32 GameSettings_GetMemoryCardStatus(s32 device, s8 bForce) {
    typedef struct SaveFileRef {
        u32 device;
        PTR32(SaveFile) data;
        PTR32(const char) name;
        u32 version;
        u32 size;
    } SaveFileRef;
    extern u8 *g_pSavedGameData;
    static u32 s_curCount;
    static s32 s_curStatus;
    static s32 s_curActiveDevice;  /* port: a device number, not a pointer */
    static u32 s_curMemStatus = 0xFFFFFFFF;
    s32 status;
    s32 prevDevice;
    s32 handle;
    MCP *mcp;
    s8 ok;
    SaveFileRef file;
    u32 prevMemStatus;
    u64 freeBytes;
    u64 totalBytes;

    status = 2;
    if (++s_curCount >= 30) {
        s_curCount = 0;
    } else if (!g_bRefreshMC && !bForce && s_curActiveDevice == device + 10) {
        return s_curStatus;
    }
    prevDevice = s_curActiveDevice;
    s_curActiveDevice = device + 10;
    g_bRefreshMC = 0;
    do {
        prevMemStatus = s_curMemStatus;
        s_curMemStatus = FileManager_GetDeviceStatus(device + 10);
        if (s_curMemStatus == 1) {
            status = 1;
            if (prevMemStatus == s_curMemStatus && !g_bRefreshMC_FileList && !bForce && prevDevice == device + 10) {
                return s_curStatus;
            }
            mcp = GameSettings_LoadMCP();
            if (mcp != NULL) {
                SETP(file.name, GETP(g_gameInfo[mcp->gameType].fileName));
                file.version = g_gameInfo[mcp->gameType].version;
                file.size = g_gameInfo[mcp->gameType].gameDataSize;
            } else {
                SETP(file.name, "saveFile");
                file.version = 0;
                file.size = file.version;
            }
            if (!FileManager_IsDeviceFormatted(device + 10)) {
                status = 4;
            } else {
                SETP(file.data, (SaveFile *)g_pSavedGameData);
                ok = 0;
                if ((handle = File_Open(device + 10, GETP(file.name), 0, NULL)) != -1) {
                    File_Read(handle, SAVE_FILE_SIZE(file.size), GETP(file.data));
                    if (GETP(file.data)->magic == SAVE_FILE_MAGIC && GETP(file.data)->version == file.version &&
                        GETP(file.data)->checksum == FileManager_GetChecksum(file.version, (u8 *)&GETP(file.data)->settings)) {
                        ok = 1;
                    }
                    File_Close(handle);
                }
                if (ok) {
                    if (!((SaveFile *)g_pSavedGameData)->settings.slots[0].valid) {
                        status = 0;
                    }
                } else if ((handle = File_Open(device + 10, GETP(file.name), 0, NULL)) != -1) {
                    File_Close(handle);
                    status = 9;
                } else {
                    FileManager_GetDeviceFreeSpace(device + 10, &freeBytes, &totalBytes);
                    if (FileManager_GetDeviceStatus(device + 10) == 0) {
                        status = 2;
                    } else if (freeBytes < 0x1C000) {
                        status = 3;
                    } else {
                        status = 0;
                    }
                }
            }
            s_curStatus = status;
            return status;
        } else if (s_curMemStatus == 3) {
            switch (FileManager_GetDeviceLastError(device + 10)) {
            case -11:
                status = 14;
                break;
            case -10:
                status = 13;
                break;
            case -9:
                status = 12;
                break;
            case -8:
                status = 11;
                break;
            case -7:
                status = 10;
                break;
            case -6:
                status = 8;
                break;
            case -5:
                status = 4;
                break;
            case -4:
                status = 5;
                break;
            case -3:
                status = 6;
                break;
            case -2:
                status = 7;
                break;
            case 0:
                break;
            case -1:
                status = 3;
                break;
            default:
                break;      /* an unknown error keeps the status, as the original's table does */
            }
        }
    } while (s_curMemStatus == 2);
    s_curStatus = status;
    return status;
}


void GameSettings_DetermineIfOverwritingFile(void)
{
    if (g_bValidFileName[g_codeVariables.fileIndex - 1])
    {
        g_codeVariables.bOverwritingFile = 1;
    }
    else
    {
        g_codeVariables.bOverwritingFile = 0;
    }
}


void GameSettings_GetSaveGameName(s32 *letters) {
    MCP *mcp;
    char name[12];
    s32 i;

    if (g_bValidFileName[g_codeVariables.fileIndex - 1]) {
        strncpy(name, g_fileNames[g_codeVariables.fileIndex - 1], 11);
    } else {
        mcp = GameSettings_LoadMCP();
        switch (mcp != NULL ? mcp->gameType : 0) {
        case 0:
            sprintf(name, "HW VEL X %d", g_codeVariables.fileIndex);
            break;
        case 1:
            sprintf(name, "DD RESCUE%d", g_codeVariables.fileIndex);
            break;
        default:
            sprintf(name, "SAVE GAME%d", g_codeVariables.fileIndex);
            break;
        }
    }
    for (i = 0; i < 10; i++) {
        if (name[i] >= 'A' && name[i] <= 'Z') {
            letters[i] = name[i] - 'A';
        } else if (name[i] >= '0' && name[i] <= '9') {
            letters[i] = name[i] - '0' + 26;
        } else {
            letters[i] = 36;
        }
    }
}


extern u8 g_saveFileCheckSum[];  /* typed per function below */

void GameSettings_SetSaveGameName(u32 *letters) {
    extern u8 *g_pSavedGameData;
    #define g_saveFileCheckSum (*(s32 *)(void *)&g_saveFileCheckSum)
    extern GameInfo g_gameInfo[2];
    u32 device;
    GameInfo info;
    SaveFile *data;
    s32 index;
    MCP *mcp;
    s32 handle;
    s32 sum;
    s32 i;

    if (Port_OnlineActive()) {
        return;                 /* port: nothing done online reaches a save */
    }

    device = g_codeVariables.device;
    for (i = 0; i < 10; i++) {
        if (letters[i] < 26) {
            g_saveFileName[i] = (s8)letters[i] + 'A';
        } else if (letters[i] < 36) {
            g_saveFileName[i] = letters[i] - 26 + '0';
        } else {
            g_saveFileName[i] = ' ';
        }
    }
    g_saveFileName[10] = 0;
    mcp = GameSettings_LoadMCP();
    if (mcp != NULL) {
        SETP(info.fileName, GETP(g_gameInfo[mcp->gameType].fileName));
        index = g_gameInfo[mcp->gameType].gameDataSize;
    } else {
        SETP(info.fileName, "saveFile");
        index = 0;
    }
    data = (SaveFile *)g_pSavedGameData;
    handle = File_Open(device + 0xA, GETP(info.fileName), 0, 0);
    if (handle != -1) {
        File_Read(handle, SAVE_FILE_SIZE(index), data);
        File_Close(handle);
        sum = data->checksum;
    } else {
        sum = -1;
    }
    g_saveFileCheckSum = sum;
#undef g_saveFileCheckSum
}



char *GameSettings_GetActiveMemoryCardFileName(s8 bNoDefault, s32 index, char *defaultName) {
    extern u8 *g_pSavedGameData;
    static s32 cachedStatus = -1;
    static u32 cachedMemorySlot = (u32)-1;
    u32 i;
    u32 size;
    u32 version;
    SaveFile *data;
    s32 handle;
    s8 ok;
    u32 slot;  /* port: memory card slot number */
    s32 status;
    GameInfo info;
    MCP *mcp;
    SaveFile *save;
    u32 hour;
    u32 hour12;

    slot = g_codeVariables.device - 1;
    status = GameSettings_GetMemoryCardStatus((s32)g_codeVariables.device, 0);
    if (cachedMemorySlot != slot || status != cachedStatus || g_bRefreshMC_FileList) {
        cachedMemorySlot = slot;
        cachedStatus = status;
        g_bRefreshMC_FileList = 0;
        memset(g_bValidFileName, 0, 8);
        if (status == 1) {
            mcp = GameSettings_LoadMCP();
            if (mcp != NULL) {
                SETP(info.fileName, GETP(g_gameInfo[mcp->gameType].fileName));
                version = g_gameInfo[mcp->gameType].version;
                size = g_gameInfo[mcp->gameType].gameDataSize;
            } else {
                SETP(info.fileName, "saveFile");
                info.version = 0;
                version = info.version;
                size = version;
            }
            data = (SaveFile *)g_pSavedGameData;
            ok = 0;
            if ((handle = File_Open(slot + 0xB, GETP(info.fileName), 0, NULL)) != -1) {
                File_Read(handle, SAVE_FILE_SIZE(size), data);
                if (data->magic == SAVE_FILE_MAGIC && data->version == version &&
                    data->checksum == FileManager_GetChecksum(version, (u8 *)&data->settings)) {
                    ok = 1;
                }
                File_Close(handle);
            }
            if (ok) {
                save = (SaveFile *)g_pSavedGameData;
                for (i = 0; i < 8; i++) {
                    g_bValidFileName[i] = save->settings.slots[i].valid;
                    if (g_bValidFileName[i] == 0) {
                        strcpy(g_fileNames[i], defaultName);
                        break;
                    }
                    hour = save->settings.slots[i].hour;
                    hour12 = hour;
                    if (hour == 0) {
                        hour12 = 12;
                    } else if (hour > 12) {
                        hour12 = hour - 12;
                    }
                    sprintf(g_fileNames[i], "%10s    %2d/%2d/%4d %2d:%02d %s", save->settings.slots[i].name,
                            save->settings.slots[i].month, save->settings.slots[i].day, save->settings.slots[i].year, hour12,
                            save->settings.slots[i].minute, hour >= 12 ? "PM" : "AM");
                }
            }
        }
    }
    if (g_bValidFileName[index - 1]) {
        return g_fileNames[index - 1];
    }
    if (!bNoDefault && (index - 1 == 0 || g_bValidFileName[index - 2])) {
        return defaultName;
    }
    return NULL;
}



/* port: the cars a game can unlock (not the numbers ids.lock reserves) */
static u32 Port_PlayableCars(void) {
    u32 i, n = 0;

    for (i = 0; i < Port_ContentCount(PORT_CONTENT_CAR); i++) {
        n += !Port_ContentReserved(PORT_CONTENT_CAR, i);
    }
    return n;
}

char *GameSettings_GetActiveMemoryCardLevelDetails(void) {
    extern u8 *g_pSavedGameData;
    extern s8 g_bRefreshMC_FileInfo;
    static s32 cachedStatus = -1;
    static u32 cachedMemorySlot = (u32)-1;
    static u32 cachedFileSlot = -1;
    static char levelDetails[256];
    u32 slot;  /* port: memory card slot number */
    s32 status;
    u32 fileSlot;
    SaveFile *data;
    MCP *mcp;
    HotWheelsGameData *save;
    u32 i;
    u32 mission;
    u32 challenge;
    u32 cars;
    u32 items;
    u32 battles;
    u32 races;

    slot = g_codeVariables.device - 1;
    status = GameSettings_GetMemoryCardStatus((s32)g_codeVariables.device, 0);
    fileSlot = g_codeVariables.fileIndex - 1;
    if (cachedMemorySlot != slot || status != cachedStatus) {
        g_bRefreshMC_FileInfo = 1;
    }
    if (cachedFileSlot != fileSlot || g_bRefreshMC_FileInfo) {
        cachedMemorySlot = slot;
        cachedFileSlot = fileSlot;
        cachedStatus = status;
        if (fileSlot >= 8 || status != 1) {
            return NULL;
        }
        data = (SaveFile *)g_pSavedGameData;
        mcp = GameSettings_GetMCP();
        switch (mcp != NULL ? mcp->gameType : 0) {
        case 0:
            save = (HotWheelsGameData *)SAVE_FILE_GAME_DATA(data, sizeof(HotWheelsGameData), cachedFileSlot);
            if (data->settings.slots[cachedFileSlot].valid) {
                mission = 1;
                for (i = 5; i < 19; i++) {
                    if (save->tracks[i]) {
                        mission = i;
                    }
                }
                challenge = 1;
                for (i = 39; i < 57; i++) {
                    if (save->tracks[i]) {
                        challenge = i;
                    }
                }
                cars = 0;
                for (i = 0; i < sizeof(save->cars); i++) {   /* port: was 33 */
                    if (save->cars[i]) {
                        cars++;
                    }
                }
                /* port: and the cars past the array the slot has (JSON save) */
                cars += Port_ContentKeptUnlocked(PORT_CONTENT_CAR, GameSettings_PortKept(cachedFileSlot));
                items = 0;
                for (i = 0; i < 9; i++) {
                    if (save->items[3 + i]) {
                        items++;
                    }
                }
                races = 0;
                for (i = 0; i < 2; i++) {
                    if (save->tracks[0x21 + i]) {
                        races++;
                    }
                }
                battles = 0;
                for (i = 0; i < 4; i++) {
                    if (save->tracks[0x17 + i]) {
                        battles++;
                    }
                }
                sprintf(levelDetails, "Mission %d|Challenge %d|Available Cars %d|Available Items %d|Available Races %d|Available Battles %d|Completed %d%%",
                        mission - 4, challenge - 38, cars, items + 3, races + 4, battles + 4,
                        (u32)(100.0f * ((f32)(cars + items + (mission - 4) + (challenge - 38) + (races + 4) + (battles + 4) - 13) /
                                      /* port: 75, of which 33 cars (reserved numbers never unlock) */
                                      (f32)(Port_PlayableCars() + 42))));
                g_codeVariables.currentMission = mission - 5;
            } else {
                levelDetails[0] = 0;
                g_codeVariables.currentMission = 0;
            }
            break;
        case 1:
            levelDetails[0] = 0;
            g_codeVariables.currentMission = 0;
            break;
        }
    } else {
        levelDetails[0] = 0;
        g_codeVariables.currentMission = 0;
    }
    return levelDetails;
}



u8 GameSettings_SaveGeneralGameData(void) {
    extern u8 *g_pSavedGameData;
    GameInfo info;
    s32 status;
    s32 handle;
    s8 ok;
    SaveFile *data;
    u32 version;
    u32 size;
    s32 device;
    MCP *mcp;

    status = GameSettings_GetDefaultMemoryCardStatus(&device, 1);
    if (status != 1 && status != 0) {
        return 0;
    }
    mcp = GameSettings_LoadMCP();
    if (mcp != NULL) {
        SETP(info.fileName, GETP(g_gameInfo[mcp->gameType].fileName));
        version = g_gameInfo[mcp->gameType].version;
        size = g_gameInfo[mcp->gameType].gameDataSize;
    } else {
        SETP(info.fileName, "saveFile");
        info.version = 0;
        version = info.version;
        size = version;
    }
    data = (SaveFile *)g_pSavedGameData;
    ok = 0;
    if ((handle = File_Open(device + 0xA, GETP(info.fileName), 0, NULL)) != -1) {
        File_Read(handle, SAVE_FILE_SIZE(size), data);
        if (data->magic == SAVE_FILE_MAGIC && data->version == version &&
            data->checksum == FileManager_GetChecksum(version, (u8 *)&data->settings)) {
            ok = 1;
        }
        File_Close(handle);
    }
    if (!ok) {
        memset(data->settings.slots, 0, sizeof(data->settings.slots));
    }
    memcpy(g_generalGameSettings.slots, data->settings.slots, sizeof(g_generalGameSettings.slots));
    memcpy(&data->settings, &g_generalGameSettings, sizeof(GeneralGameSettings));
    data = (SaveFile *)g_pSavedGameData;
    ok = 0;
    if ((handle = File_Open(device + 0xA, GETP(info.fileName), 5, NULL)) != -1) {
        data->magic = SAVE_FILE_MAGIC;
        data->version = version;
        data->checksum = FileManager_GetChecksum(version, (u8 *)&data->settings);
        if (File_Write(handle, SAVE_FILE_SIZE(size), data)) {
            ok = 1;
        }
        File_Close(handle);
    }
    if (ok) {
        g_codeVariables.mcResults[0] = 1;
    } else {
        g_codeVariables.mcResults[0] = 0;
    }
    return g_codeVariables.mcResults[0];
}



u8 GameSettings_SaveGame(void) {
    typedef struct SaveFileRef {
        u32 device;
        PTR32(const char) name;
        u32 version;
        u32 size;
    } SaveFileRef;
    void GetSystemDate(s32 *year, s32 *month, s32 *day, u32 *hour, s32 *minute);
    extern u8 *g_pSavedGameData;
    extern u8 *g_pGameData;
    #define g_saveFileCheckSum (*(u32 *)(void *)&g_saveFileCheckSum)
    SaveFileRef file;
    SaveFile *data;
    u32 slot;
    s32 status;
    s8 ok;
    s32 handle;
    MCP *mcp;

    if (Port_OnlineActive()) {
        return 1;               /* port: nothing done online reaches a save */
    }

    file.device = g_codeVariables.device;
    slot = g_codeVariables.fileIndex - 1;
    status = GameSettings_GetMemoryCardStatus(file.device, 1);
    mcp = GameSettings_LoadMCP();
    if (mcp != NULL) {
        SETP(file.name, GETP(g_gameInfo[mcp->gameType].fileName));
        file.version = g_gameInfo[mcp->gameType].version;
        file.size = g_gameInfo[mcp->gameType].gameDataSize;
    } else {
        SETP(file.name, "saveFile");
        file.version = 0;
        file.size = file.version;
    }
    if ((status != 0 && status != 1) || g_saveFileCheckSum != GameSettings_GetSaveFileChecksum(file.device, GETP(file.name), file.size)) {
        g_codeVariables.mcResults[0] = 0;
        return 0;
    }
    data = (SaveFile *)g_pSavedGameData;
    ok = 0;
    if ((handle = File_Open(file.device + 0xA, GETP(file.name), 0, NULL)) != -1) {
        File_Read(handle, SAVE_FILE_SIZE(file.size), data);
        if (data->magic == SAVE_FILE_MAGIC && data->version == file.version &&
            data->checksum == FileManager_GetChecksum(file.version, (u8 *)&data->settings)) {
            ok = 1;
        }
        File_Close(handle);
    }
    if (!ok) {
        memset(data->settings.slots, 0, sizeof(data->settings.slots));
    }
    while (slot != 0) {
        memcpy(SAVE_FILE_GAME_DATA(data, file.size, slot), SAVE_FILE_GAME_DATA(data, file.size, slot - 1), file.size);
        memcpy(&data->settings.slots[slot], &data->settings.slots[slot - 1], sizeof(SaveSlotInfo));
        slot--;
    }
    memcpy(g_generalGameSettings.slots, data->settings.slots, sizeof(g_generalGameSettings.slots));
    memcpy(&data->settings, &g_generalGameSettings, sizeof(GeneralGameSettings));
    data->settings.slots[0].valid = 1;
    strcpy(data->settings.slots[0].name, g_saveFileName);
    GetSystemDate(&data->settings.slots[0].year, &data->settings.slots[0].month,
                  &data->settings.slots[0].day, &data->settings.slots[0].hour,
                  &data->settings.slots[0].minute);
    GameSettings_GatherGameData();
    memcpy(SAVE_FILE_GAME_DATA(data, file.size, 0), g_pGameData, file.size);
    Port_ContentNoteLiveSlot(Port_SavesJson() ? 0 : -1);   /* port: the JSON save writes the entries past the arrays there */
    {
        s8 wok;
        s32 whandle;
        SaveFile *wdata;
        wdata = (SaveFile *)g_pSavedGameData;
        wok = 0;
        if ((whandle = File_Open(file.device + 0xA, GETP(file.name), 5, NULL)) != -1) {
            wdata->magic = SAVE_FILE_MAGIC;
            wdata->version = file.version;
            wdata->checksum = FileManager_GetChecksum(file.version, (u8 *)&wdata->settings);
            if (File_Write(whandle, SAVE_FILE_SIZE(file.size), wdata)) {
                wok = 1;
            }
            File_Close(whandle);
        }
        if (wok) {
            g_codeVariables.mcResults[0] = 1;
        } else {
            g_codeVariables.mcResults[0] = 0;
        }
    }
    g_bRefreshMC = 1;
    g_bRefreshMC_FileList = 1;
    g_bRefreshMC_FileInfo = 1;
    if (g_codeVariables.mcResults[0]) {
        s_portSaveIndex = 1;   /* port: a save goes to slot 0 */
    }
    return g_codeVariables.mcResults[0];
#undef g_saveFileCheckSum
}

/* port: something was unlocked (a car, track or item: code variables 0x64,
 * 0x65, 0x66, 0x68, set from the game's data, e.g. race results): autosave
 * at the end of the frame (GameSettings_PortAutoSaveUnlocks). Read the stored
 * flags, not GetCodeVariable, which reports everything unlocked under the
 * unlock-all cheats. */
void GameSettings_PortNoteUnlock(s32 var, u32 arg, u32 val) {
    MCP *mcp;
    s8 old;

    if (val == 0 || (var != 0x64 && var != 0x65 && var != 0x66 && var != 0x68)) {
        return;
    }
    mcp = GameSettings_LoadMCP();
    switch (mcp != NULL ? mcp->gameType : 0) {
    case 0:
        old = var == 0x64 ? (arg < Port_ContentCount(PORT_CONTENT_CAR) ? Port_ContentUnlocked(PORT_CONTENT_CAR, arg) : 1)
            : var == 0x65 ? (arg < Port_ContentCount(PORT_CONTENT_TRACK) ? Port_ContentUnlocked(PORT_CONTENT_TRACK, arg) : 1)
            : var == 0x66 ? (arg < Port_ContentCount(PORT_CONTENT_ITEM) ? Port_ContentUnlocked(PORT_CONTENT_ITEM, arg) : 1)
            : (arg < 5 ? g_HotWheelsGameData.extras[arg] : 1);
        break;
    case 1:
        old = var == 0x64 ? (arg < 0x14 ? g_DDRescueGameData.cars[arg] : 1)
            : var == 0x65 ? (arg < 0xA ? g_DDRescueGameData.missions[arg] : 1)
            : var == 0x68 ? (arg < 5 ? g_DDRescueGameData.extras[arg] : 1) : 1;
        break;
    default:
        old = 1;
        break;
    }
    if (!old) {
        s_portUnlocked = 1;
    }
}

/* Main_Loop, once a frame: save after new unlocks (not in the attract-mode
 * demo, code variable 0x198). One save for several unlocks at once. */
void GameSettings_PortAutoSaveUnlocks(void) {
    if (!s_portUnlocked || Port_OnlineActive()) {
        return;
    }
    s_portUnlocked = 0;
    if (GameSettings_GetCodeVariable(0x198, 0) != 0) {
        return;
    }
    Port_Log("autosave: unlocked something");
    GameSettings_PortAutoSave();
}

/* port: what's done online stays out of saves: the game data as it was comes back
 * when the session ends, unlocks and all. */
static HotWheelsGameData s_portOnlineSaved;

void GameSettings_PortOnlineBegin(void) {
    s_portOnlineSaved = g_HotWheelsGameData;
    Port_ContentStash(0);   /* and the entries past its arrays */
}

void GameSettings_PortOnlineEnd(void) {
    g_HotWheelsGameData = s_portOnlineSaved;
    Port_ContentFromGameData();
    Port_ContentStash(1);
    s_portUnlocked = 0;
}

/* port: autosave, where the game would remind the player to save (leaving
 * Options after changing a setting: Port_Menu.c). Saves over the save in use,
 * as choosing it in Save Game would (it moves to slot 0), or makes a new one
 * with the game's default name ahead of the others. */
void GameSettings_PortAutoSave(void) {
    #define g_saveFileCheckSum (*(u32 *)(void *)&g_saveFileCheckSum)
    if (Port_OnlineActive()) {
        return;
    }
    const char *name = "saveFile";
    u32 size = 0;
    s32 status;
    s32 n;
    MCP *mcp;

    status = GameSettings_GetMemoryCardStatus(1, 1);
    if (status != 0 && status != 1) {
        Port_Log("autosave: save file unusable (status %d)", status);
        return;
    }
    mcp = GameSettings_LoadMCP();
    if (mcp != NULL) {
        name = GETP(g_gameInfo[mcp->gameType].fileName);
        size = g_gameInfo[mcp->gameType].gameDataSize;
    }
    g_codeVariables.device = 1;
    if (s_portSaveIndex == 0 || g_saveFileName[0] == 0) {
        for (n = 0; n < SAVE_FILE_SLOTS - 1 && g_generalGameSettings.slots[n].valid; n++) {
        }
        g_codeVariables.fileIndex = n + 1;
        if (g_saveFileName[0] == 0) {
            snprintf(g_saveFileName, sizeof(g_saveFileName), "HW VEL X %d", (int)(n + 1));
        }
    } else {
        g_codeVariables.fileIndex = s_portSaveIndex;
    }
    /* SaveGame refuses a file that changed since the game last read it */
    g_saveFileCheckSum = GameSettings_GetSaveFileChecksum(1, name, size);
    if (GameSettings_SaveGame()) {
        Port_Log("autosave: \"%s\"", g_saveFileName);
    } else {
        Port_Log("autosave: failed");
    }
    #undef g_saveFileCheckSum
}





u8 GameSettings_LoadGame(void) {
    extern u8 *g_pSavedGameData;
    extern u8 *g_pGameData;
    extern GameInfo g_gameInfo[2];
    s32 slot;
    u32 device;
    s32 handle;
    s8 ok;
    SaveFile *data;
    u32 version;
    SaveFile *saved;
    u32 size;
    GameInfo info;
    MCP *mcp;
    u32 i;

    device = g_codeVariables.device;
    slot = g_codeVariables.fileIndex - 1;
    mcp = GameSettings_LoadMCP();
    if (mcp != NULL) {
        SETP(info.fileName, GETP(g_gameInfo[mcp->gameType].fileName));
        version = g_gameInfo[mcp->gameType].version;
        size = g_gameInfo[mcp->gameType].gameDataSize;
    } else {
        SETP(info.fileName, "saveFile");
        version = 0;
        size = version;
    }
    data = (SaveFile *)g_pSavedGameData;
    ok = 0;
    if ((handle = File_Open(device + 0xA, GETP(info.fileName), 0, NULL)) != -1) {
        File_Read(handle, SAVE_FILE_SIZE(size), data);
        if (data->magic == SAVE_FILE_MAGIC && data->version == version &&
            data->checksum == FileManager_GetChecksum(version, (u8 *)&data->settings)) {
            ok = 1;
        }
        File_Close(handle);
    }
    if (!ok) {
        g_codeVariables.mcResults[1] = 0;
        return 0;
    }
    saved = (SaveFile *)g_pSavedGameData;
    memcpy(g_pGameData, SAVE_FILE_GAME_DATA(saved, size, slot), size);
    if (g_pGameData == (u8 *)&g_HotWheelsGameData) {
        /* port: the registry takes the struct back, and the entries past
         * its arrays from the JSON save's slot; a chosen car number the
         * data doesn't have, or one ids.lock keeps for a car that's away,
         * is car 0, as in a new game (-1 from the JSON save: a car it keeps
         * the id of); an item it doesn't have is none */
        Port_ContentFromGameData();
        Port_ContentLoadKept(GameSettings_PortKept(slot));
        if (g_HotWheelsGameData.vehicle < -1 || g_HotWheelsGameData.vehicle >= (s32)Port_ContentCount(PORT_CONTENT_CAR) ||
            (g_HotWheelsGameData.vehicle >= 0 && Port_ContentReserved(PORT_CONTENT_CAR, (u32)g_HotWheelsGameData.vehicle))) {
            g_HotWheelsGameData.vehicle = 0;
        }
        if (g_HotWheelsGameData.item < -1 || g_HotWheelsGameData.item >= (s32)Port_ContentCount(PORT_CONTENT_ITEM)) {
            g_HotWheelsGameData.item = -1;
        }
    }
    memcpy(&g_generalGameSettings, &saved->settings, sizeof(GeneralGameSettings));
    g_codeVariables.mcResults[1] = 1;
    s_portSaveIndex = g_codeVariables.fileIndex;   /* port: the save in use */
    g_bRefreshMC = 1;
    g_bRefreshMC_FileList = 1;
    g_bRefreshMC_FileInfo = 1;
    for (i = 0; i < 11; i++) {
        g_codeVariables.cheatsEnabled[i] = 0;
    }
    return g_codeVariables.mcResults[1];
}


s32 GameSettings_FormatMemoryCard(void)
{
    u8 result;

    result = FileManager_FormatDevice(g_codeVariables.device + 0xA);
    g_codeVariables.mcResults[2] = result;
    g_bRefreshMC = 1;
    g_bRefreshMC_FileList = 1;
    g_bRefreshMC_FileInfo = 1;
    return result;
}



s32 GameSettings_DeleteGameFile(void) {
    extern GameInfo g_gameInfo[2];
    static s8 bFirstTime = 1;
    static MCP *pMCP;
    u32 device;
    MCP *mcp;
    void *pack;
    const char *name;
    u8 result;

    if (Port_OnlineActive()) {
        return 0;               /* port: nothing done online reaches a save */
    }

    device = g_codeVariables.device + 0xA;
    if (bFirstTime) {
        bFirstTime = 0;
        pack = FileStreaming_InitializeDataPack(FileStreaming_LoadDataPack("mcp", 3, 0, 0), 3, 1);
        if (pack == NULL) {
            mcp = NULL;
            goto done;
        }
        pMCP = DataPack_GetScript(pack, 0);
    }
    mcp = pMCP;
done:
    name = (mcp != NULL) ? GETP(g_gameInfo[mcp->gameType].fileName) : "saveFile";
    result = File_Delete(device, name);
    g_bRefreshMC = 1;
    g_codeVariables.mcResults[2] = result;
    g_bRefreshMC_FileList = 1;
    g_bRefreshMC_FileInfo = 1;
    return result;
}


