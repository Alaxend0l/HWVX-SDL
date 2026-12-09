# How many cars a Battle can hold (experiment notes)

Question: the Battle Options' Opponents row stops at 3, so retail runs at most 1 human + 3 AI
(4 cars) in a battle. How many cars could the engine actually hold at once, with its structures
as they are? Measured, not guessed: this is a ceiling study; the feature shipped at 16 total
(1 human + 15 AI) and 0.5 raises the cap to 32 (1 + 31) in the one named constant `PORT_AI_MAX`.

## What retail does

* The Opponents row is a variable of the Battle Options screen (screen S0 of `interface_0`):
  var `v2`, min 1, max 3, offset 3; row object 24 (`rec 3`), value object 25 prints
  `names(v2, 5)` = "1"/"2"/"3". The value steps wrap against the screen variable's min and max
  (`InterfaceManager.c:1577-1585`, `:537-540`), so the row's range is the variable's range.
* It is code variable `0x133`. `State_ProgressionManager.c:740` reads it:
  `max = 0x133 + 1`, and with `cnt` human players
  `numAIToActivate = (cnt < max) ? max - cnt : 0`.
* `numAIToActivate` is a *budget over the world's AI spawn tiles*: the loading loop
  (`State_ProgressionManager.c:782-786`) walks the tile cars and for every tile with
  `port > humanPorts` does `if (--numAIToActivate < 0) return;`, so past the budget the tile
  never gets its vehicle `info` and no car is made. Tiles with `port <= 4` are the human slots.
* All 8 GC battle worlds have exactly 7 tile cars: ports `[1,2,3,4,6,6,6]` — four human slots
  and three AI spawns. The retail ceiling is in the *level data* as much as in the code.
* Offline, if the round-mode variable `0x12D` is 0, `numAIToActivate = 100000`
  (`State_ProgressionManager.c:743-744`): then the level's own AI tiles decide the count. A
  battle's options set `0x12D`, so `0x133` rules there.
* `0x133` is written in three places, which matters for any raised cap: the title screen's demo
  loop sets it to 3 (`State_TitleScreen.c:205`, and it runs *after* a test start's write, so a
  start-time knob alone is too early), online sets it to 0 (`Port_Online.c:565`, `:662`), and the
  menu's One Player's opponents choice writes it as the round is set up (`Port_Menu.c:1320`,
  `CODEVAR_OPPONENTS`). Nothing clamps it: `GameSettings_SetCodeVariable` stores it straight into
  `g_codeVariables.numCars` (`GameSettings.c:591`).
* The level file's `appends`/`starts` section (`Port_Level.c`) adds tile cars at load, up to
  `LEVEL_MAX_APPEND 4096` elements (`Port_Level.c:158`), and a copy may be taken from an AI tile
  (`fromPort: 6`, `Port_Level.c:1951-1966`) so it carries the AI's `info`, `scripts`, ranges and
  `maxVehicle`. **The level data is not the wall.**

## The walls, as audited

Order for 1 human + N AI, first wall first.

| # | structure | size today | file:line | what happens past it |
|---|---|---|---|---|
| 1 | `PlayerPools.cars` (AICar players) | 4 | `PlayerManager.c:16` | `PlayerManager_NewAIPlayer` returns NULL and `State_GamePlay.c:217-221` skips the tile: silent, one car missing |
| 2 | `ThingPools.cars` (car things) | 8 | `include/ThingManager.h:42`, init `ThingManager.c:483` | `ThingManager_DARYL_CreateThing` returns NULL, then `State_GamePlay.c:230` writes `GETP(car->car)->base.trigger` → NULL deref, fatal |
| 3 | `ThingManager_GetActiveCars` | loop hardcodes `i < 8`, `max` ignored | `ThingManager.c:1464-1476` | cars past 8 invisible to AI targeting, radar, projectiles; growing the loop alone stack-smashes the six `Thing *cars[8]` caller buffers (`Player.c:207`, `AI_CarA.c:590`, `:1192`, `AI_Creature.c:230`, `Port_Autopilot.c:492`, `ThingManager.c:1556`) |
| 4 | `ThingManager_GetAllTargets` | `targets[32]` | `ThingManager.c:1507` | cars + items past 32: the target list is truncated |
| 5 | `g_aCI` (pairs pushed apart per frame) | 8 | `ThingManager.c:575`, array `data_gen.c:176` (1280 B = 16 slots) | `Dprintf("out of CI slots")`, the pair is not tracked → possible double impulses |
| 6 | `CollisionPairCache`, `CollisionTriCache` | 4 each | `CollisionThing.c:7`, `CollisionTriangle.c:5` | LRU eviction, recompute: slowdown only |
| 7 | `OConvexHullHolder` | 8 | `CollisionThing.c:29` | `OUT OF CONVEX HULLS!!!!`, NULL returns |
| 8 | per-port result code variables | 4 (+4 online extras) | `include/common.h:440-475`, guards `GameSettings.c:497,514` | past them `GameSettings_PortBadIndex` logs once and the read is 0 / the write ignored |
| 9 | results-screen rows | 4 per page; offline `ceil(count/4)` pages (`Port_RoundScreen.c`), online still 2 | `Port_Online.c:1490-1537`, `Port_RoundScreen.c` | offline: all 16 page through in turn; a 9th online player still has no row |
| 10 | `TileCar.port` (u8) | 1-4 human, 5-8 online humans, `0xFF` reserved | `include/World.h:37`, `Port_Online.c:780-794` | a level-data field, no engine cap; keep `0xFF` free |

Spare room without touching a pinned layout:

* `g_thingManager_DARYL[1005440]` (`data_gen.c:1547`) against `sizeof(ThingPools)` = 0x7ABC0
  → 502,720 bytes free, i.e. ~349 more 0x5A0 car slots. The `_Static_assert`s at
  `ThingManager.h:55-63` pin the pool offsets, so the extras have to be *appended* (their own
  statics on the same free lists), not grown in place.
* `g_playerManager[16832]` (`data_gen.c:1355`) against 0x20E0 → 5 more 0x670 AICar slots.
* `g_aCI[1280]` holds 16 CollisionInfo of 0x50, so `g_aCI` can go 8 → 16 in place.

Audited answer: **8 cars total with nothing but the pools extended** (1 human + 7 AI), because
wall 2 is 8 and walls 3-7 are set at 8 too. Past 8 the number is whatever the extended stores
and the loops are raised to; the only hard ceilings after that are the collision work per frame
(every car pair is a pair to test) and the game running the whole simulation on one thread at
60 Hz.

## Measured

Method: `HWVX_START=race:mode=battle,world=bat1_l1,opponents=O` (the opponents knob is only in
the test file `Port_Start.c`) over a level file that appends 24 AI starts copied from the
world's own port-6 spawns (`/tmp/opencode/battleai/level.json`, from
`tools/xdl_level.py compile`), and the experiment stores of `include/Port_BattleAI.h`
(`PORT_AI_MAX 16`, extra thing slots for cars/racks/tracers on the retail free lists,
`GetActiveCars` bounded by `max`, `g_aCI` 16, `PORT_TRACER_TRAILS` trails). `HWVX_STATS=1`,
960x720, fixed 60 Hz steps, no frame dumps, one run at a time. The runner
(`/tmp/opencode/play16.sh`) ends with the round: `State_GamePlay.c` now logs
`gameplay: the round is over: leaving for state N` once per round when
`g_bExitStateGamePlay` is set (`:656`, `:661`, `:682`, `:686`), and the run stops EXTRA
seconds after that line, so nothing runs on the summary screens.

| opponents | tile cars | cars spawned (log) | first wall seen | ms/frame | draws/frame | vertices/frame | process MB |
|---|---|---|---|---|---|---|---|
| 3 | 31 | 1 human + 3 AI | (retail path, no wall) | 0.97 | 718 | 30,900 | 116.1 |
| 15 | 31 | 1 human + 15 AI | substep jam, then the debris pool (`type 6`, 128) | 5.1 → 540 | 873 → 2,017 | 52,900 → 141,900 | 173.1 |
| 5 | | | | | | | |
| 8 | | | | | | | |
| 12 | | | | | | | |
| 20 | | | | | | | |
| 27 | | | | | | | |

The 16-car row is `/tmp/opencode/bt/p15e.log`: the pools and the trails held (the log shows
`thinglog: 2400 things: … car 16`), and the run was stopped by hand at frame 3,060 when the
frame time reached half a second. It is the interesting row: **the stores are not what breaks at
16 cars, the collision solver is.** Step by step, from the same log:

| game frames | substeps/frame (avg, worst) | frames that ran the 102 out | cars launched off the level | ms/frame |
|---|---|---|---|---|
| 0-300 | 4.5, 17 | 0 | 0 | 5.1 |
| 300-600 | 4.5, 102 | 2 | 0 | |
| 600-900 | 14.8, 102 | 93 | 0 | |
| 900-1200 | 28.9, 126 | 296 | 8 | |
| 1800-2100 | 22.0, 126 | 321 → 367 | 8 | |
| 2700-3000 | 30.5, 126 | 787 | 8 | 244 |
| 3000-3060 | | | | 540 |

```
physics: a car at 3027 -147 2097 is moving at 17603: off the level     (y -147, and seven more,
physics: a car at 2369 -1651 3020 is moving at 17697: off the level     y down to -1,651)
things: no free slot of type 6 left                                     (THING_TYPE_DEBRIS, 128)
```

All 16 cars jam, then 8 of them are launched by the escape pass at ~17,600 units/s under the
floor - the atom blaster launch, with a whole battle's worth of cars doing it at once. The frame
then costs what 102 substeps and a screenful of sparks cost: 2,017 draws and 141,900 vertices a
frame against 718 and 30,900 at 4 cars, and 32 ms/frame at frame 2,880 rising to 540 ms/frame at
3,060. The `g_aCI` 16 pairs were never the limit in this run (`0 car pairs dropped`), so the jam
comes from the cars and the level, not from the pair store being small.

The 3-opponents row is the baseline: one local player parked at the start, `HWVX_STATS=1`,
960x720, fixed 60 Hz steps; 305,000 game frames in 330 s of real time, so the run itself costs
a fifth of a frame.

### What actually stopped a 15-AI battle, in the order it stopped

Two walls showed up before any of the pools in the table above did:

1. **The world's vehicle pack list** (above): 12 of the 27 AI tiles are the demoted human tiles
   and their pick lands past the list's end → the loading screen never finishes.
2. **The weapon trails: `Tracer tracers[32]` (`Tracer.c:56`), indexed by
   `TracerThing.index` at `TracerThing` + 0xB4.** `Tracer_FindFree` (`Tracer.c:59-67`) scans the
   32 and returns 32 when they are all busy; `Tracer_Init` does not check it, so it clears and
   uses `tracers[32]`, past the end of the array (`Tracer.c:94-95`). A 16-car battle fills the
   32 trails within a second of the AI starting to shoot, and the next `Tracer_Move` takes a
   float from outside the array as a handle:

   ```
   ERROR: bad handle 0x4522AA0F                (0x4522AA0F is the float 2598.66: a world position)
   #4 Port_HandleToPtrSlow  #5 Tracer_Move  #6 MotionState_MoveSlaves  #7 CarA_Move
   ```

   So the practical first wall for a 16-car battle is 32 trails, not the 8-slot car pool: the
   pool was already raised for the experiment, and the trails were not. Grown with the car count
   (`PORT_TRACER_TRAILS`), and `Tracer_Init` now releases the thing instead of writing past the
   array when there is no trail left.
3. **The collision solver jams, and the cars leave the level.** With 16 cars in one arena the
   per-frame substep loop of `ThingManager_MoveThings_DARYL_SUBTICK` is the wall the eye sees:
   cars clip through each other and the level and end up wedged, which is the same mechanism as
   the atom blaster launch (`docs-pending/atom-blaster-oob-jam.md`): the
   `while (elapsed < dt && …)` loop runs its 102 substeps out, the escape pass
   (`ThingManager.c:1142`) forces `elapsed = g_fDeltaTimeSec` and integrates whatever velocity the
   jam invented, and the car launches at thousands of units/s or ends up under the floor. Two
   things make it likelier the more cars there are, both measured now that the pools are out of
   the way:
   * `g_aCI` is only `PORT_CI_MAX` 16 entries and `CI_Add` drops the pair when it is full
     (`ThingManager.c:626-643`): the two things are then free to be pushed together again in the
     same frame, so the substep count grows. 16 cars can want far more than 16 pairs a frame.
   * every jam frame costs the frame budget: 102 substeps instead of 1-5, which is what a
     single-threaded 60 Hz loop cannot pay for many times over.

   Counted per round, one log every 300 frames (`physics: …`): frames, substeps (average and
   worst), how many frames ran the 102 out, how many car pairs were dropped for want of a slot,
   and how many cars were seen moving at over 1,000 units/s or outside y -100…500 (the launch's
   signature).

### Measured: the physics at 15 AI, with and without the two guards

One 15-AI battle each, FAST mode (`HWVX_NO_VIWAIT=1 HWVX_NO_VSYNC=1`), the autopilot driving
player 1, the `physics:` log every 300 frames and the `frame N:` gpu line every 300. Run-to-run the
pile-ups are different, so read the columns as ranges, not as one number:

| | jam fix off | jam fix on | fall guard on, jam fix off | jam fix + fall guard |
|---|---|---|---|---|
| frames in the run | 3,000 | 1,800 | 2,100 | 1,800 |
| substeps/frame (avg / worst) | 32.6 / 126 | 24.4 / 110 | 25.9 / 126 | 24.4 / 110 |
| frames that ran the 102 out | 598 | **2** | 453 | 2 |
| car pairs dropped for want of a slot | 0 | 0 | 0 | 0 |
| cars seen off the level | 8 (y −1,651, ~17,600 u/s) | 0 (see below) | rescued instead of lost | 0 |
| fall guard rescues | – | – | 1 | 0 |
| ms/frame (median / worst) | 5.1 / **217.8** | 4.7 / 12.8 | 3.8 / 17.7 | 4.8 / 13.0 |
| process | 172 MB | 171 MB | 171 MB | 175 MB |

(`jamoff3`, `jamOn3`, `f_jamOff`, `f_jamOn` under `/tmp/opencode/bt/`.)

What the two guards do, in the numbers:

* **The jam fix's third guard - ending a wedged frame instead of running all 102 of its
  sub-steps - is what pays for the frame time**: 598 jam frames out of 3,000 became 2 out of 1,800,
  and the worst frame went from 218 ms to 13 ms. The first two guards (the corner sweep and the
  post-frame clamp) already kept every car on the level - with all three, nothing was thrown
  through the floor, and the only `off the level` log lines left are the speed half of the test
  alone: one car pinned against the floor by geometry, creeping up to ~1,000 u/s at y 48. The
  first cut of this guard counted small-but-honest time-of-impact steps as "no progress" and froze
  cars (`autopilot: FAILED: stuck: under 20 units moved in 10 s`); the guard now still *takes* the
  sub-floor step and only ends the frame after eight of them in a row, reset by any normal step.
* **The fall guard is the net under the other half**: with the jam fix off a car still gets thrown
  out of the world, and instead of falling for the rest of the round it came back once -
  `fall guard: a car at 3215 -450 2909, 17686 units/s, has left the world (its terrain stops at 0):
  back on its tile at 3598 6 2022`. `bat1_l1`'s collision grid bottom is y 0, so the guard reaches
  for a car at y −256; the same run with the jam fix on logged **no** rescues, which is the check
  that it is not firing on cars that are simply playing.
* Pools, again, were not the wall in any of these runs: `0 car pairs dropped`, and the debris pool
  (`debris[128]`, `type 6`) stopped truncating the round when the experiment added
  `PORT_THING_EXTRA_DEBRIS` slots alongside the other thing pools.

### The jam is in the release at the release's own car count

The same counters at the retail 3 AI opponents (`f_retail3`, jam fix off): 56 of 58,800 frames ran
the 102 substeps out - rare, as it should be with four cars - and when it happened the signature was
unchanged. One car sitting at `3026 1 2724`, its position moving by a unit at a time, logged
velocities of 2,374, then 11,611, 16,175, 24,724, 40,561 and 117,036 units/s. So "the car's own
position rounding, divided by a sub-step of tens of nanoseconds" is not a bug that only appears with
more cars; more cars only make it happen several times a second, and the guard is the same fix for
the same fault either way.

### Where the fall guard's line sits, read off the release's data

`tools/world_lib.py` over the 57 world packs of the GC rip (`/tmp/opencode/floorscan.py`, read
only): for each world, the bottom of its collision pack against the lowest place the game puts a car
- its `TileCar` starts and its nav points - and against the height of its own lowest kill plane.

* No world places a car below the guard's line. The tightest is `bat7_l1`: its lowest nav point is
  245 units above the line, and most worlds have the full 256 of margin or more (`bat1_l1` grid
  bottom 0, line -256, its lowest start tile 0; `world5` - Underworld, no teleporters - grid bottom
  -845, line -1,101, its lowest start tile -265).
* Half the worlds have no plane for a fallen car at all: `world5`, `world5l1`, `bat2_l9`, `bat3_l6`,
  `bat5_l1`, `bat7_l1`, `bat8_l1`, the `ch5` levels and the `race5`/`race6` levels have no
  teleporter records. That is the hole the guard covers.
* One world has a plane *below* its terrain grid: `world3l3`, plane at y -1,069 against a grid that
  stops at -245. Taking only the collision grid would have caught its cars 568 units before its own
  plane, so the guard's line is the lower of the grid bottom and the world's lowest plane, minus 256
  (`Port_FallGuard.c`'s `WorldFloor`). Turbine Sands is the ordinary case: plane -421, grid bottom
  -350.
* The release's `±100/500` test in the experiment's launch detector (`ThingManager.c`) is not a
  usable line: `bat5_l1`'s whole collision grid is y -632..-273, so every car in that arena is
  "off the level" by that test. The guard's line is per world.

What is still not good at 15 AI with everything on: the autopilot sometimes calls the run
`FAILED: stuck` - a car pinned between other cars and the floor stops making progress, which is a
different fault from the one being fixed here (it is a pile-up, not the solver inventing speed),
and one car pinned that way was seen reaching ~1,000 u/s, under the launch scale but not still.

## Two things the retail code does with more AI cars, found by playing at 16

* **The AI's vehicle pick can run off the end of the world's vehicle pack list, and retail hangs
  on the loading screen when it does.** The pick is `id = (codevar 0xCB port 1 + rand(0..0x24) +
  iterationNum) % (car->maxVehicle + 1)` (`State_ProgressionManager.c:790-796`) and `maxVehicle`
  is the *tile's*: `bat1_l1`'s tiles say 32, but its `vehiclePackList` has packs for ids 0-31
  only. A pick of 32 makes `FileStreaming_InitializeDataPack` return NULL, the loading state
  returns 8 and never finishes: the loading screen sits there for ever (2,400 frames a second of
  nothing, `thinglog: … things: none`). Retail reaches this too, at about one round in 33 per AI
  tile — it is not new, just rare with 3 AI tiles and likely with more. The level's `patches`
  cannot fix it: `maxVehicle` is marked "a number the game indexes with", so a patch over it is
  refused (`level: not applied: patch 0: over a number the game indexes with`) and the whole
  level is then not applied. Any real feature has to bound the pick by the pack list's own end.
* **The unused human spawn tiles become AI tiles** when `0x198` is set, which the title screen
  does (`State_TitleScreen.c:204`): `State_ProgressionManager.c:712-730` rewrites the ports of
  all but one human tile to 6, so in a one-player battle the world offers 6 AI tiles rather than
  3, and those inherit the human tile's `maxVehicle`. The log shows it: `tile 0 port 6`,
  `tile 2 port 6`, …, `tile 1 port 1`.

## What it means for the feature

The feature is capped at 32 total (1 human + 31 AI) in one named constant, whatever the ceiling
is; the ceiling only says how much slack there is, and what has to be raised with it: the AI
player pool, the car thing pool (appended, not in place), `GetActiveCars` and the six caller
buffers, `g_aCI`, and the per-port result stores for ports above 8.

What the 16-car run adds is that those stores are not the binding constraint at 16. The
per-port result stores (`g_codeVariables.playerWins/playerStuntPoints/playerKills/playerWinner`,
codevars `0x191-0x194`) now take the same widening as the opponents row: the online-only extras
table (`GameSettings_PortExtraPort`) is sized to `PORT_AI_MAX` and reachable offline, so an
AI car's port 5-16 kills and wins land in a table instead of
`codevar: set 0x193 with argument 6, past its table: ignored`. The order the
walls actually appear in, playing at the cap, is: the world's vehicle pack list, the 32 weapon
trails, and then the physics itself - the substep loop jams on cars wedged against cars, the jam
launches them off the level, and the frame time follows. So 15 AI is only playable if the feature
also takes the fixes for that jam, and they now exist as two rows on the launcher's Settings page:
the **substep budget** (`substeps=on`, `Port_SubstepBudgetOn`: each thing settles its own 12
contacts a frame instead of every thing sharing the release's 102, so one wedged car runs out its
own share and no other car loses the frame - the measured 598 jam frames above are that freeze)
and the **fall guard** (`fallfix=on`, `Port_FallFixOn`,
`game/Port_FallGuard.c`: the net under a car the level's own data would never bring back). Both are
off by default, because off is the release's physics exactly - which is what the attract demo and
the frame-identical tests run against - so the question the feature has to answer is whether to
leave them to the player or to imply them above the release's 3 AI opponents. The debris pool the
sparks of a 16-car pile-up exhaust (`debris[128]`, thing type 6) is raised in the experiment with
`PORT_THING_EXTRA_DEBRIS`; a real feature wants the same for its extra cars. Without the two
switches, a cap of 16 is a cap on a battle that destroys itself in about 15 game seconds: the
measured columns above are the difference. (The first cut of the fix, the **jam fix** - the corner
sweep, the corner-velocity clamp, the sub-step floor and the post-frame speed clamp those columns
measure - has since been replaced by the per-car budget, which stops the freeze at its source
instead of clamping what it invents.)

## As shipped in 0.5

`PORT_AI_MAX` went 16 → 32 and everything appended sizes off it: 28 extra car slots, 56 racks,
112 tracers, 224 debris, 40 vehicle packs, the Opponents row to 31, the free-port loop and the
per-port result stores. A 1 + 31 round spawns 32 distinct shuffled cars, ends (32 players, winner
port 20), and pages the results in 8 - the layout asserts and the frame-identical tests hold. One
more wall showed up only at 17+ cars: `Gfx_Add2DRectangleRenderWindow`'s `rects[0x20]` queue is
used solely by the two rects of each car's health bar, its own wrap its only reset, so the never
cleared count ends at `total % 0x20` (2 at 17: all but one bar vanish) - the queue grew to
`0x60`, eating 0x40 of the pad after it and keeping `0xA2B80` (`Gfx_DisplayList.c`). Still
unproven at 32: `g_aCI`'s 16 pair slots against 496 possible pairs a frame, frame pacing under
the `12 × 32` substep budget, and multi-round matches with respawn churn. Glitchy behaviour - a
respawn `FAILED:` frame here and there - is expected at this density.
