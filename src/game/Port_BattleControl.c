/* The battle's extra spawn tiles follow the level's own control actions.
 *
 * A level holds its cars at the start line and releases them at go with the
 * trigger system's `vehicle_change_control` action (Player.c): mode 0x22 sets
 * the driver's `flags & 1`, anything else clears it, and the two control
 * readers honour it - the human's brakes and centres the stick
 * (Player_DefaultControlReader), the AI's input is skipped
 * (Player_AIControlReader) - while the car still falls from its spawn point
 * and settles, because the world keeps simulating. The same action at
 * round-over holds them again. The action names its cars through the level's
 * tile handles, and a 16-car battle's extra tiles (the world's last AI tile
 * repeated past the level's own, State_ProgressionManager.c) are not in any
 * level file, so they never get the hold or the release: they drive off
 * before go and keep driving after the round is over.
 *
 * So the level's own lock/unlock is applied to the appended tiles' cars too,
 * exactly as the action does for its own - the online path's extra-subject
 * list (`Port_OnlineListExtras` in the same function) being the precedent.
 *
 * Port-only file.
 */
#include "common.h"
#include "game_protos.h"        /* GameSettings_GetControllerSettings, Input_SetForceFeedbackActive, Player_DefaultControlReader */
#include "CarA.h"               /* CarA, Player.flags, CARA_PLAYER */
#include "World.h"              /* WORLD(), TileCar */
#include "Port_BattleControl.h"
#include "Port_Level.h"         /* Port_LevelControl */

static u32 s_base;              /* the level's own tile count; 0 when no battle copy was made */

void Port_BattleControlSetBase(u32 numRetailTiles) {
    s_base = numRetailTiles;
}

void Port_BattleControlMirror(u32 mode) {
    World *world = WORLD();
    TileCar *tc;
    u32 k;

    if (s_base == 0 || world == NULL) {
        return;
    }
    tc = GETP(world->tileCars);
    for (k = 0; k < world->numTileCars; k++) {   /* all tiles: the level's own handles point at the replaced table */
        CarA *car = GETP(tc[k].car);
        Player *player;
        s32 isHuman;

        if (car == NULL) {
            continue;           /* despawned: nothing to hold, as the action's NULL check does */
        }
        player = CARA_PLAYER(car);
        if (player == NULL) {
            continue;
        }
        isHuman = ((void *)GETP(player->controlReader) == (void *)Player_DefaultControlReader);
        if (mode == 0x22) {
            if (isHuman) {
                Input_SetForceFeedbackActive(player->device, 0);
            }
            player->flags |= 1;
        } else {
            if (isHuman) {
                Input_SetForceFeedbackActive(player->device, GameSettings_GetControllerSettings(player->port)->data[0]);
            }
            player->flags &= ~1;
        }
        Port_LevelControl(mode == 0x22, isHuman);
    }
}
