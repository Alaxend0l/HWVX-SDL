/* The out-of-world guard: bring back a car that has left the world (the launcher's Settings
 * row "Fall guard", graphics.cfg "fallfix=on|off", HWVX_FALLFIX overrides, Port_FallFixOn).
 *
 * The game has one answer to a car leaving the world, and the level author has to place it: a
 * Teleporter with flag bit 4 (Thing.c's Teleporter_Contains) is a height - its matrix's
 * translation y - and a car under it, once per pass, takes the teleporter's damage (never
 * enough to finish the car) and is moved to one of its destinations. Half the worlds have no
 * such record: Turbine Sands has a plane at y -421, Underworld has no teleporters at all, and
 * five of the Battle arenas none either. Below the collision grid there is nothing to stop a
 * car either - CollisionTerrain.c answers a square outside the grid with the empty cell 0 - so
 * it falls, with gravity added every frame and no terminal speed anywhere: its health never
 * reaches 0, so nothing releases the car, no respawn timer starts, and in Joyride nothing ever
 * resets the round. It falls for the rest of the round with the camera behind it.
 *
 * The guard is the same test with nothing to author: a car below the bottom of the world's own
 * collision grid, or 10,000 units from its centre (the distance Thing.c already calls gone), is
 * put back on the tile it was spawned from, standing still, with the damage a kill plane would
 * have given it and its AI path dropped so it looks for a new one. Worlds that do have a plane
 * keep using it: the line is put under their lowest plane as well as under their terrain, because
 * one level (world3l3) has its plane 568 units below the bottom of its own collision grid.
 *
 * Port-only file. */
#ifndef PORT_FALLGUARD_H
#define PORT_FALLGUARD_H

/* Every car of the frame, after the frame's physics has run
 * (ThingManager_MoveThings_DARYL_SUBTICK): the ones that have left the world go back to their
 * tile. Does nothing while the option is off. */
void Port_FallGuard_Sweep(void);

/* Cars it has brought back, for the physics log line (ThingManager.c). */
u32 Port_FallGuard_Rescues(void);

#endif
