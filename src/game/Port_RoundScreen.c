/* The round screen — the level script's interface whose end answers with a round
 * reset (the same one Port_TriggerRoundSummary finds) — shows four players: its
 * label rows read the port tags c196(1-4), the names cCB, the kills c193, the
 * won rounds c191 and the winner c194. A 16-car battle (the Opponents row past
 * 3, State_ProgressionManager.c) scores all sixteen ports in those tables
 * (GameSettings_PortExtraPort), but the card's rows sit 62px apart between the
 * header at y 60 and the buttons at y 351, so sixteen never fit one page. They
 * page four at a time in turn, every ROUND_SCREEN_PAGE_MS: while the screen is
 * up, each row's variable is read one port over for the page — exactly how the
 * online summary reads players 5-8 in its second page (Port_Online.c's
 * Port_OnlineInterfaceRead). The screen is recognized by its four c196(1-4)
 * label variables, so nothing has to remember which header it was.
 * Port-only file; InterfaceManager calls the two hooks beside Port_Online's. */
#include "common.h"
#include "Interface.h"
#include "game_protos.h"        /* GameSettings_GetCodeVariable, PlayerManager_PlayerCount */
#include "Port_BattleAI.h"       /* PORT_AI_RETAIL */
#include "Port_Online.h"         /* Port_InterfaceIsUp, Port_OnlineActive */
#include "Port_RoundScreen.h"
#include <SDL3/SDL.h>

#define ROUND_SCREEN_PAGE_MS 3000   /* the online summary's page time */

/* The round screen: type 1 variables c196(1) through c196(4), the label rows. */
static int IsRoundScreen(const void *header) {
    const InterfaceHeader *h = header;
    const IfaceVarList *vl;
    const IfaceVar *vars;
    u8 seen[PORT_AI_RETAIL] = {0};
    u32 i;

    if (h == NULL) {
        return 0;
    }
    vl = GETP(h->vars);
    if (vl == NULL || (vars = GETP(vl->vars)) == NULL) {
        return 0;
    }
    for (i = 0; i < vl->count; i++) {
        const IfaceCodeVar *cv = GETP(vars[i].code);
        const IfaceVarValue *arg;

        if (vars[i].type != IFACE_VAR_CODE || cv == NULL || cv->id != 0x196
                || (arg = GETP(cv->arg)) == NULL || arg->isVar
                || arg->value < 1 || arg->value > PORT_AI_RETAIL) {
            continue;
        }
        seen[arg->value - 1] = 1;
    }
    for (i = 0; i < PORT_AI_RETAIL; i++) {
        if (!seen[i]) {
            return 0;
        }
    }
    return 1;
}

/* The round's players in pages of the card's four rows. */
static u32 NumPages(void) {
    u32 count = PlayerManager_PlayerCount();

    return count > PORT_AI_RETAIL ? (count + PORT_AI_RETAIL - 1) / PORT_AI_RETAIL : 1;
}

static u64 s_upSince;   /* when the screen came up, 0: down */

/* The page on show: the first, until the first page's time is up. */
static u32 Page(void) {
    u64 now = SDL_GetTicks();

    return (u32)((now - s_upSince) / ROUND_SCREEN_PAGE_MS) % NumPages();
}

int Port_RoundScreenPaging(const void *header) {
    u64 now = SDL_GetTicks();

    if (Port_OnlineActive() || !IsRoundScreen(header)) {
        return 0;
    }
    if (Port_InterfaceIsUp(header)) {
        if (s_upSince == 0) {
            s_upSince = now;
            if (NumPages() > 1) {
                Port_Log("round screen: %u players: %u pages of %u, %dms each",
                        PlayerManager_PlayerCount(), NumPages(), PORT_AI_RETAIL, ROUND_SCREEN_PAGE_MS);
            }
        }
        return NumPages() > 1;
    }
    s_upSince = 0;
    return 0;
}

int Port_RoundScreenRead(const void *header, u32 id, u32 arg, s32 *out) {
    u32 page;

    if (!Port_RoundScreenPaging(header) || arg < 1 || arg > PORT_AI_RETAIL) {
        return 0;
    }
    switch (id) {
    case 0xCB:
    case 0x191:
    case 0x192:
    case 0x193:
    case 0x194:
    case 0x196:
        page = Page();
        *out = (s32)GameSettings_GetCodeVariable(id, arg + PORT_AI_RETAIL * page);
        return 1;
    }
    return 0;
}
