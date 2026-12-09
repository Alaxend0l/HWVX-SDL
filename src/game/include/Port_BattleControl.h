/* The battle's extra spawn tiles follow the level's own `vehicle_change_mode`
 * control actions - the start-line hold and the go release (Port_BattleControl.c).
 * Port-only file. */
#ifndef PORT_BATTLECONTROL_H
#define PORT_BATTLECONTROL_H

#include "common.h"

/* Record how many tiles the level file itself has, when the battle's heap
 * copy appends the extra ones (State_ProgressionManager.c); 0 leaves the
 * mirror off. */
void Port_BattleControlSetBase(u32 numRetailTiles);

/* Replay the mode the level's action just applied to its own tiles on the
 * appended ones (ActionVehicleChangeMode). */
void Port_BattleControlMirror(u32 mode);

#endif
