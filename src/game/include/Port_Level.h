/* Levels of one's own over a base world (docs-pending/mission-editor.md):
 * a registered track's records (triggers, volumes, timers, variables,
 * strings) and field patches, compiled by tools/xdl_level.py from a source
 * project into a level file (JSON, the project's own data only: links name
 * the base world's records by path, never by bytes), applied to the world
 * pack as the level loads. Port-only file. */
#ifndef PORT_LEVEL_H
#define PORT_LEVEL_H

#include <stddef.h>

/* LoadWorldProcess, before the world pack's pointers are refreshed (its
 * triggers activated) of the MCP's world path `world`: the level of
 * registered track `track` (-1: a base level) applies its file, if its mod gives one (Port_ModsTrackLevel), or
 * HWVX_LEVEL=<file> for any level (tests, the editor's test drive).
 * HWVX_LEVEL_START=x,y,z,rotY moves player 1's start (radians: forward is
 * sin rotY, 0, cos rotY). */
void Port_LevelWorldLoaded(void *worldPack, const char *world, int track);
/* Applies a level file to a loaded world pack whose triggers aren't active
 * yet (the viewer: a world on show). 1 on success; else 0 and why in err.
 * What an earlier file put in goes first. */
int Port_LevelApply(void *worldPack, const char *world, const char *path, char *err, size_t errSize);
/* Takes out what a level put into `worldPack` (its pack is going), restoring
 * the base world's tables and patched fields. Any pack: does nothing for
 * the others. */
void Port_LevelPackReleased(void *dataPack);
/* Takes out the level applied to `worldPack` (if any), the pack staying: a level can be
 * applied to it again (the viewer's level {path: null}). */
void Port_LevelTakeOut(void *worldPack);
/* The level applied now: its id and file (NULL: none). */
const char *Port_LevelCurrent(const char **path);

/* HWVX_TESTDRIVE=1 (the editor's test drive): StateManager_GotoState's
 * change; once a race was on, leaving it for the menus quits the game. */
void Port_LevelStateChanged(int from, int to);
/* The state last reported there: the StateManager's current id
 * (STATE_NONE.., -1 before the first transition). */
int Port_LevelState(void);
/* ActionVehicleChangeControl: a car's control locked or unlocked (human:
 * the player's); logs when the player can first drive. */
void Port_LevelControl(int locked, int human);

/* ActionLoadInterfacePack, ActionPlayInterfacePack: the game-owned copy of an interface
 * pack name (a level's parameter lists go with the level; the slots keep the pointer).
 * NULL if none could be kept. */
const char *Port_LevelPackName(const char *name);

/* DataPack_LoadDataPack: a world pack's pointer slots (offsets into its
 * blob), kept for the world loaded last: a level's "appends" grow the
 * world's arrays and move every pointer into them (tileCars, a quadrant's
 * items and effect points, objectives). */
void Port_LevelNotePack(void *dataPack, const unsigned int *pointers, unsigned int numPointers);
/* Tests: HWVX_LEVEL_SWEEP=1 checks each world pack --convert-xdl loads (Port_Level.c). */
void Port_LevelSweep(void *worldPack, const char *name);

/* The applied level's volume i (a WorldVolume) and its id
 * (level://volumes/NAME): 1, or 0 past the last (the viewer draws them). */
int Port_LevelVolume(int i, const void **volume, const char **id);

/* A BSPN0 shape's bounds (a volume's: the box around the cells inside it, from its planes'
 * corners): 1, or 0 when it isn't bounded or not a BSP (at most maxNodes nodes); numNodes
 * (if not NULL): the nodes it reaches. A level moves a base BSP volume by patching its center
 * (which the game never reads for a BSP): the port moves its planes by the change. */
int Port_LevelBspBounds(const void *bsp, unsigned int maxNodes, float lo[3], float hi[3], unsigned int *numNodes);

/* The viewer, after a level's appends moved arrays of the world (tileCars,
 * a quadrant's items and effect points, objectives) into copies of ours,
 * element i of the base array <-> element i of the copy:
 * LiveOf: a pointer into a moved base array -> the same place in the copy
 * (else p itself). BaseOf: a pointer into a copy -> the same place in the
 * base array (the pack's bytes, for offsets into it), NULL for an element
 * the level appended (no place in the pack); else p itself. */
void *Port_LevelLiveOf(const void *p);
const void *Port_LevelBaseOf(const void *p);

#endif
