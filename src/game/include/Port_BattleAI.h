/* The Battle car cap and the extra stores that size it.
 *
 * The retail game has 4 human ports and at most 4 AI cars (the Battle Options' Opponents
 * row is 1-3, and State_ProgressionManager switches on `0x133 + 1 - humans` of the world's
 * AI spawn tiles). Every store that holds a car is sized for that: the thing pool has 8
 * cars, the player pool has 4 AICars, the per-port result code variables have 4.
 *
 * This header only sizes extra stores appended after the retail pools - the retail pools
 * and their offsets are left alone, so the _Static_asserts that pin the GameCube layout
 * still hold - so the cap is measured with HWVX_START=...,opponents=N.
 *
 * Port-only file.
 */
#ifndef PORT_BATTLEAI_H
#define PORT_BATTLEAI_H

/* The retail counts. */
#define PORT_AI_RETAIL 4

/* How many AI cars the extra stores hold: the feature's cap is 32 cars in all,
 * 1 human + 31 AI. */
#define PORT_AI_MAX 32
#define PORT_AI_EXTRA (PORT_AI_MAX - PORT_AI_RETAIL)

/* Thing slots the extras need next to the retail pools: a car's wildcard rack (retail 16
 * for 8 cars), its weapon tracers (retail 32) and its sound sequences (retail 128). */
#define PORT_THING_EXTRA_CARS PORT_AI_EXTRA
#define PORT_THING_EXTRA_RACKS (PORT_AI_EXTRA * 2)
#define PORT_THING_EXTRA_TRACERS (PORT_AI_EXTRA * 4)

/* Debris (type 6, retail 128): the chunks a damaged car throws off and the sparks a hit
 * leaves behind. Four times the cars on one level empties it mid-battle - after that
 * `no free slot of type 6 left` and nothing a car hits makes any mess. */
#define PORT_THING_EXTRA_DEBRIS (PORT_AI_EXTRA * 8)

/* The vehicle packs resident at once: `g_MaxStreamingDataPacks[0]` (data_gen.c) is 8, which is
 * the 7 cars a retail round has plus one spare. A tile whose car is the 9th vehicle gets no
 * pack - FileStreaming_InitializeDataPack answers NULL past the slots - and retail then
 * returns 8 from the loading state, so the loading screen waits for ever. */
#define PORT_VEHICLE_PACKS (PORT_AI_MAX + 8)

/* The collision pairs already pushed apart in a frame (g_aCI): retail uses 8 of them, and
 * the array in data_gen.c holds 16 (its 1280 bytes, twice the original size). With N cars
 * the pairs a frame makes grow as N * (N - 1) / 2. */
#define PORT_CI_MAX 16

/* 3D sound sources (AudioManager.c's `g_sources`, a port Allocate, not a pinned
 * retail array): retail's 100 covers its 8 cars' three sources each - wind,
 * engine, rolling - plus items and sequences. A round of PORT_AI_MAX cars
 * needs 3 per car; past 100 SoundManager_CreateSource answers -1 and CarA.c
 * writes through it: SoundSource_Set(-1, 8, &sample) stores at g_sources - 40
 * and dies (the 0.5 flatpak's two battle SIGSEGVs). */
#define PORT_SOUND_SOURCES (100 + PORT_AI_EXTRA * 3)

/* The weapon trails (Tracer.c's `tracers[]`, which each tracer thing indexes by its
 * `index` field): retail has 32 and no way out when they are all busy - Tracer_FindFree
 * returns 32, Tracer_Init then uses tracers[32] out of bounds, and the next Tracer_Move
 * reads a float as a handle (`bad handle 0x4522AA0F`) and dies in Port_HandleToPtrSlow.
 * Kept in step with the tracer things above. */
#define PORT_TRACER_TRAILS (32 + PORT_THING_EXTRA_TRACERS)

#endif
