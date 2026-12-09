/* The out-of-world guard (Port_FallGuard.h). Port-only file. */
#include "common.h"
#include "AI.h"
#include "CarA.h"
#include "World.h"
#include "ThingManager.h"
#include "Port_FallGuard.h"

/* How far below that line a car may get before the guard reaches for it. The margin also keeps
 * the guard out of the way of the worlds whose ground sits right at the bottom of their grid. */
#define FALLGUARD_BELOW 256.0f
/* Teleporter flag bit 4, Thing.c's TELEPORTER_KILL_PLANE: the record is a height (its matrix's
 * translation y) rather than a sphere. */
#define FALLGUARD_PLANE 4
/* Thing.c's own test for a thing that has gone too far (Teleporter_Contains). Sideways escapes
 * come here eventually: the thing grid clamps them to its edge cells, so they stay collidable,
 * but the terrain has stopped answering them long before. */
#define FALLGUARD_AWAY 10000.0f
/* What the fall costs the car, as a kill plane's `damage` does: health never goes under 1, so
 * the guard never hands the other side a kill. */
#define FALLGUARD_DAMAGE 100

static u32 s_rescues;
static int s_tilesUnderTheWorld;

u32 Port_FallGuard_Rescues(void) {
    return s_rescues;
}

/* The lowest a car of this world may get: the bottom of its collision grid, which is where the
 * terrain stops answering (CollisionTerrain.c: the cell of a square outside the grid is cell 0,
 * an empty one), or the height of the world's own lowest kill plane when that is lower - the
 * guard stays under the planes the level's author placed, so those keep doing their work. Read
 * over the release's 57 world packs: Turbine Sands' plane is y -421 against a grid that stops at
 * -350, and world3l3's is y -1,069 against a grid that stops at -245, so the grid alone would
 * have reached that world's cars 568 units before its own plane did. 0 when there is no
 * collision yet. */
static int WorldFloor(f32 *y) {
    World *w = WORLD();
    WorldCollision *col = w != NULL ? GETP(w->collision) : NULL;
    u32 i;
    f32 low;

    if (col == NULL) {
        return 0;
    }
    low = col->min.y;
    for (i = 0; i < w->numTeleporters; i++) {
        Teleporter *tp = &GETP(w->teleporters)[i];

        if ((tp->flags & FALLGUARD_PLANE) != 0 && tp->numDest != 0 && tp->mtx.v[3].y < low) {
            low = tp->mtx.v[3].y;
        }
    }
    *y = low;
    return 1;
}

/* The tile the car was spawned from, or one the world offers for it: the tiles the game itself
 * respawns cars at are the ones with mode 1 (Player.c's respawn in a kills round takes the
 * farthest of those). */
static TileCar *CarTile(CarA *car) {
    Player *player = GETP(car->base.player);
    TileCar *tile = player != NULL ? GETP(player->tileCar) : NULL;
    u32 i, n = World_GetTotalTiles_Car();

    if (tile != NULL) {
        return tile;
    }
    for (i = 0; i < n; i++) {
        TileCar *t = World_GetTileCar(i);

        if (t != NULL && t->mode == 1) {
            return t;
        }
    }
    return n != 0 ? World_GetTileCar(0) : NULL;
}

/* Puts the car back on its tile and leaves it as a kill plane leaves a car: still, damaged, its
 * path gone so the AI looks for a new one (what Teleporter_ResetCarNav does). */
static void PutBackOnTile(CarA *car, TileCar *tile) {
    Thing *t = &car->base;
    Matrix4 mtx;

    SetOrientation(&mtx, tile->rotY, tile->rotX, tile->rotZ);
    *THING_MTX(t) = mtx;
    SubMatrixToQuaternion(THING_MTX(t), &t->quat);
    t->pos = tile->pos;
    t->pos.y += 10.0f;   /* what every respawn in the game adds */
    t->vel.x = t->vel.y = t->vel.z = 0.0f;
    t->pushVel.x = t->pushVel.y = t->pushVel.z = 0.0f;
    car->localAxis.x = car->localAxis.y = car->localAxis.z = 0.0f;         /* its spin */
    car->angularMomentum.x = car->angularMomentum.y = car->angularMomentum.z = 0.0f;
    t->health -= FALLGUARD_DAMAGE;
    if (t->health < 1) {
        t->health = 1;
    }
    car->navPointIndex = -1;
    car->stuckCounter = 0;
    if (!Player_IsHuman(GETP(t->player))) {
        ((AICar *)GETP(t->player))->pathIndex = 0x20;   /* none */
        ((AICar *)GETP(t->player))->stuckTimer = -0x78;
    }
    CarA_StuntFail(car);   /* as crossing a kill plane does (CarA_Move) */
}

void Port_FallGuard_Sweep(void) {
    f32 floorY;
    Thing *t;

    if (!Port_FallFixOn() || !WorldFloor(&floorY)) {
        return;
    }
    for (t = GETP(g_thingManager_DARYL.activeList); t != NULL; t = GETP(t->next)) {
        CarA *car;
        TileCar *tile;

        if ((u8 *)GETP(t->vtable) != g_carAVTable) {
            continue;
        }
        if (t->pos.y >= floorY - FALLGUARD_BELOW && MagnitudeVector(&t->pos) <= FALLGUARD_AWAY) {
            continue;
        }
        car = (CarA *)t;
        tile = CarTile(car);
        if (tile == NULL || tile->pos.y < floorY - FALLGUARD_BELOW) {
            /* its only way back is under the world too: the level's data is the problem, and
             * putting it there again each frame would be the same hole with a log line on it */
            if (!s_tilesUnderTheWorld) {
                s_tilesUnderTheWorld = 1;
                Port_Log("fall guard: a car is out of the world and its start tile is too "
                         "(the tile is at %.0f and the world's floor is at %.0f): leaving it",
                         (double)(tile != NULL ? tile->pos.y : 0.0f), (double)floorY);
            }
            continue;
        }
        if (s_rescues < 8) {
            Port_Log("fall guard: a car at %.0f %.0f %.0f, %.0f units/s, has left the world "
                     "(its world's floor is at %.0f): back on its tile at %.0f %.0f %.0f",
                     (double)t->pos.x, (double)t->pos.y, (double)t->pos.z,
                     (double)sqrtf(PSVECDotProduct(&t->vel, &t->vel)), (double)floorY,
                     (double)tile->pos.x, (double)tile->pos.y, (double)tile->pos.z);
        }
        s_rescues++;
        PutBackOnTile(car, tile);
    }
}
