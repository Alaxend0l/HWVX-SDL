# Atom Blaster out-of-bounds jam → speed launch: mechanism

Status: mechanism fully confirmed by runtime capture (gdb read-only logger,
runs 5-8; run 8 closed the last gaps). No source changes made.
Repro: any level with a wall+fence pinch (x≈-3320, z≈-1315 in the run-8 level)
or the edge sink at the same spot; hold Atom Blaster (infinite ammo via
HWVX_CHEATS=1) while grinding the pinch. Worse at 30 fps than 60.

## TL;DR

Clipping out of bounds jams the per-frame collision substep loop. Each failed
substep recomputes the car's oriented-box **corner velocity as
Δcorner/dt**, where Δcorner is a float32 position difference and dt has
collapsed to ~7e-8 s. One ulp of float32 rounding at world coordinates
(~3,300 units) divided by 70 ns fabricates a ~3,400-unit/s "collision
velocity" that the impulse solver treats as real. The impulse magnitude is
proportional to that fiction, its sign flips when the noise crosses zero, and
each firing adds energy (linear **and** angular) instead of removing it. The
substep cap (101) forces `elapsed = 0.034`, so the fabricated velocity is
finally *integrated* once - the car launches at thousands of units/s.

All three symptoms are one event: the substep jam freezes the car (stop),
saturates the particle pool (effects pile up, ~512-cap `PARTICLE_SPRITE_COUNT`
in Particle.h), and runs the fake-velocity impulse hundreds of times per frame
(speed accumulates). Lower framerate makes each kick larger because the real
per-frame corner displacement grows with frame time while the collapsed dt
does not.

## Measured evidence

Capture layout (runs 5-8, all at the same pinch, `x≈-3320, z≈-1310..-1315`):
`frames.csv` (per-frame car state), `iters.csv` (per-substep: dt/elapsed/
velocity/pushVel/flags/omega), `events.csv` (per-impulse: `j`, `dot`,
`pointVel`, call site; per-sweep: dt, dir, raw corner delta dc, omega; the
strafe add/cancel pair).

1. **Substep jam.** Normal frames run 1-5 substeps; every jam frame runs the
   cap of 102 (`iters > 100` escape, ThingManager.c:1096). Position frozen
   (px/py/pz static to 0.01), `pushVel` pinned at the ±200 cap (202.9),
   flags 0x10000 (PUSHED) stuck on for the entire jam.

2. **dt collapse.** Substep dt falls from the frame slice (~1.7e-4 s) to
   **7e-8 s** and stays there (ROT rows: 100/102 substeps at dt=7e-8 at fc
   9018). The `dt <= 0` stuck brake (flag 0x40, ThingManager.c:851) never
   engages because 7e-8 is positive.

3. **The fake velocity, numerically.** float32 ulp at |pos| ≈ 3,320 is
   **2.44e-4**; measured raw corner deltas are exactly `dc = 0.000244`
   (= 1 ulp). `0.000244 / 7e-8 = 3,488` ≈ the observed dir component 3,445.
   At the first real substep of the frame the same formula uses a *real*
   rotation delta (dc ≈ 7 units) over dt = 1.7e-4 → `|dir| = 42,275`
   (fc 9018, iter 2). Both variants feed the solver as real contact velocity.
   At normal dt the same sweep gives `|dir| == |omega x r|` exactly (run 6,
   fc 7320: 44.03 vs 43.99) - the formula is honest until dt collapses.

4. **Impulse solver amplifies it.** CarA_ProcessImpulse (CarA.c:695-753)
   computes `num = -(1+e) * (dir · n)` then `j` from the effective-mass
   denominator. With fabricated dir: single frame fc 9018 produced
   **j from -59,941 to +193,578**; run 7 frame-level distribution: j up to
   ±25,422. Sign flips are systematic: per-frame count of `j < 0` exactly
   matched count of `dot > 0` (separating velocity yet still kicked) in
   **397/420 frames** (run 7) - i.e. whenever the noise term crosses zero the
   impulse fires *into* the surface, injecting energy.

5. **Ratchet oscillator, not a smooth pump.** Velocity oscillates between
   discrete levels across substeps (849↔416↔87 at fc 8938-8958; 4,600↔2,586 at
   fc 8985) as kicks alternate ±; but spike substeps multiply velocity ×10-65
   (fc 8935 iter 2: 245→3,328; fc 9018 iter 2: **156→10,196**; fc 9047 peak
   internal velocity **102,901**) and the collapse after each spike lands
   *higher* than before → frame-end velocity climbs: 17→87→...→3,418→...→
   10,196 (fc 9018) → launch. Angular velocity is the tangential twin of the
   same kicks: during moderate jams ω grows **exactly +1.0 per substep**
   (fc 15460 run 7: 1.00 at iter 1 → 97.00 at iter 97), saturating near 102.

6. **Launch.** The escape pass (iters>100) forces `elapsed = 0.034` and the
   fabricated velocity is integrated once: fc 9013 run 7 shows py -2.4 → 67.5
   in a single frame; speeds at launch: 3,418 (run 7), 38,316 (run 8, after a
   210-frame jam), 34,693 (run 5). Friction then bleeds it off over ~100
   frames (38k→450).

7. **Weapon's role.** The Atom Blaster itself is not required for the pump,
   but firing is what makes it reliable and visible: (a) firing pins the
   particle pool at 512 so effects pile up (the "particle buildup" symptom);
   (b) each shot's slave/rack updates add a handful of extra contact sweeps
   and ~+17% velocity bursts synced to the fire rate (run 7, bursts every
   4-7 frames matched `trig` cadence); (c) recoil nudges the car deeper into
   the pinch. `recoil`/`trig` counters rise per burst; jams also occurred
   without firing while the weapon was holstered.

8. **Strafe-pair hypothesis is dead.** Run 8 captured both halves of the
   fixed-1/60 strafe pair (CarA.c:956 add / ThingManager.c:1126 cancel):
   `forwardAccel = 0.00` and add==cancel 1:1 in *every* frame of every jam,
   including the 38k-velocity frames. The earlier "+speed/60 per frame"
   arithmetic (run 7) was coincidental: it equals the average of the
   frame-cadence kick bursts, not the strafe pair. Nothing at the end of
   MoveThings adds velocity; all growth happens inside the substep loop.

9. **Site attribution.** 96.6% of jam impulses come from the corner sweep
   call (CarA.c:1437, inside CarA_DynamicRotation), 3.4% from the zero-time
   edge overlap (CarA.c:1446, analytic `omega x r` velocity, restitution
   0.5 - that one is honest but equally amplifying when omega is huge).

10. **Framerate law.** The kick per firing is `j ∝ Δcorner / dt_collapsed`,
    and Δcorner carries the frame's real rotation/velocity advance ∝ frame
    dt, while dt_collapsed is pinned by geometry (~7e-8, it is the time-to-
    contact of an already-interpenetrating corner, not frame dt / 102). At 30
    fps (measured dtms 33-34, vsync) the frame slice is 2x the original
    1/60 → roughly 2x kick per impulse and 2x per-frame real displacement per
    jam frame. The original GC/PS2 code shares this logic (single codebase,
    `DARYL_SUBTICK` comments); only some scalars were ever fps-normalized
    (e.g. `powf(0.9f, 60*dt)` at CarA.c:1839), so the bug predates the port.

## Why exactly 102 substeps freeze the car

ThingManager_MoveThings_DARYL_SUBTICK (ThingManager.c:605-1101) loops
`while (elapsed < dt && iters <= 100)`: advance to nearest contact, resolve,
recompute. In the pinch the car's oriented box overlaps wall *and* fence at
once; every resolution moves one corner out and pushes another in
(`pushVel` capped at ~200, undo/zero only if `THING_FLAG_PUSHED` clear -
ThingManager.c:1113-1121 - and the flag stays stuck during the whole jam),
so time-to-contact collapses to ~0 and elapsed never reaches the frame's dt.
Each pass re-enters CarA_DynamicRotation's corner sweep (CarA.c:1392-1450),
which recomputes dir from the *same* rounded positions.

## Candidate fixes (unchanged ranking, new evidence folded in)

1. **Guard the corner-velocity formula** (CarA.c ~1432): clamp
   `|dir| = |Δcorner|/dt` to a sane ceiling (e.g. the analytic
   `|omega x r| + |vel|` + margin), or compute corner velocity analytically
   as `vel + omega x r` (as the 1446 edge site already does) and use the
   swept delta only for the time parameter. This kills the ulp/dt fabric at
   the source. Highest confidence, smallest diff.
2. **Reject sub-noise contacts:** if `|Δcorner| < k * ulp(|pos|)`, treat the
   corner as resting (skip the impulse, or apply a pure positional push-out).
   Directly targets `dc == 1 ulp`.
3. **Cap impulses per frame** (or per contact pair with a dedup key): the
   solver applied 102+ impulses/frame with j to ±190k. A per-frame
   `sum|j| <= M * mass * speed_cap` clamp converts explosions into a bounded
   shove. Defense in depth.
4. **Sign guard in CarA_ProcessImpulse:** skip when `dir · n > 0`
   (separating) - cheap, but only removes the j<0 family (397/420 of the
   anomalous frames), not the big honest-direction fabrications.
5. **Clear THING_FLAG_PUSHED at frame start** (or when push-out is undone) so
   the stuck flag (0x10000 seen for every jam frame) stops disabling pushVel
   bookkeeping; necessary but not sufficient alone.
6. **Escape pass should zero velocity** when iters exceeds the cap instead of
   forcing `elapsed = 0.034` and integrating whatever accumulated (this is
   what converts 4,747 internal units/s into an actual launch).

Fixes 1+2+5 are the minimal principled set; 3/6 as insurance. All are in
shared game code, so they apply to the original game's behavior too (any
"authenticity" argument cuts both ways: the original shipped this same
launch glitch).

## Artifacts

- `gdb_glitch.py` + `launch_glitch.sh` (in /tmp/opencode): read-only logger
  (19 breakpoints, memory reads + DWARF locals only, exception-safe).
- `run5/ run6/ run7/ run8/` (same dir): captures. Run 8 is the reference
  (6 jams, all probes live; monster cluster fc 8838-9047, peak 38,316).
- Probe gotchas for future sessions: gdb Python has `read_register`, not
  `read_reg`; the logger script drives its own `continue` (`gdb < /dev/null`,
  stdin here-strings break it); STOP file detaches cleanly, kill -9 on gdb
  kills the game.
