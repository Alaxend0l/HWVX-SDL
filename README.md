# HWVX-SDL
Turning the GC Decompilation of HWVX into a portable codebase for modding and porting!

The game code comes from the [HWVX-GC-Decomp](HWVX-GC-Decomp) submodule. The
GameCube SDK it was written against (OS, GX, DVD, PAD, CARD, AX...) is replaced
by a platform layer on **SDL3** (window, input, files, threads) and
**OpenGL 3.3** or **SDL_GPU** (Vulkan, Metal, Direct3D 12) for graphics; sound
goes through SDL3's audio streams. Everything is C, built with GCC.

## Building

Requirements: GCC, CMake ≥ 3.20, Ninja (or Make), SDL3 development files.

```sh
cmake -S . -B build -G Ninja
ninja -C build
```

Packages for Windows, macOS, Linux (AppImage, Flatpak, program `.tar.gz`; x86_64
and aarch64) and Android are built by the scripts in `packaging/`, and by CI
on every push (artifacts) and version tag (GitHub Release): see
[packaging/README.md](packaging/README.md).

This software uses libraries from the [FFmpeg](https://ffmpeg.org) project
under the [LGPLv2.1](https://www.gnu.org/licenses/old-licenses/lgpl-2.1.html).
The packages (the game's and the editor's) carry FFmpeg's
libraries, which the game loads at run time to play the PC (Bink) and PS2
(MPEG-2) movies; they are not linked into it. Each GitHub Release has the
FFmpeg source they were built from beside the packages, and
`packaging/ffmpeg/build.sh` is how (packaging/README.md, "FFmpeg").

## Game data

Not included. Use your own copy of the game: the GameCube disc (an `.iso`;
Dolphin can convert a `.gcz`/`.rvz` to one: right-click the game → Convert
File…, or its extracted files: Dolphin → Properties → Filesystem → Extract
Entire Disc, which makes a `files/` folder), the PC release (its install
folder, or its CD as an `.iso` or `.cue`/`.bin`), or the PlayStation 2 disc's
files (the folder with `XPS/ENGLISH/`, or its `.iso`).

**The launcher** (`src/port/launcher.c`) has a page for each job, picked
from the tabs along the top; Play, Quit and the status line stay at the
bottom:

| page | what it holds |
|---|---|
| Play | the releases you have imported, each with "Play this" (the chosen one says "Playing this"), and the "Start the game without this window" tick |
| Games | importing and removing each release (a folder, or a disc image) and the PS2 prototype (beta), kept for its beta content later; a disc import's progress |
| Saves | **Import saves...** and its preview (below) |
| Convert | converting to `.xdl`: coming later |
| Mods | coming later |
| Settings | what `graphics.cfg` holds beyond the game's own Graphics menu, in sub-tabs (left/right on a row switches them; the last one shown is remembered): Display (windowed or fullscreen, renderer `renderer=`, resolution scale `resscale=`, PC textures `pctextures=`, draw distance `drawdist=`, split-screen detail `splitlod=`), Audio (stereo: `stereo=gc` the GameCube/PS2 pan, or `stereo=pc` the PC's wider one; movies `movies=`), Controls (mouse steering `mousesteer=`, button prompts `prompts=`), Game (main menu `mainmenu=`, substep budget `substeps=on|off`, default off, fall guard `fallfix=on|off`, default off; both are on by themselves in a round with more than 8 cars, which is more than the release can put in one arena);
| Credits | the project (MIT licence, the repository, your own copy of the game needed), what the game is built with and each one's licence (SDL3, Mbed TLS, miniaudio, stb_vorbis, stb_image, the Input Prompts glyphs), FFmpeg's LGPL line with whether the movies found it and which release, and where the licence texts are; up/down, the d-pad or stick and the mouse wheel scroll it |

The launcher opens every time the game starts, unless you tick
"Start the game without this window"; then the game boots straight into the
chosen release, and the launcher only opens when that data has gone, or when
asked: `--launcher`, or run `hwvx-launcher` (a copy of the program the build
makes; app bundles use `--launcher`). It opens on the page you saw last
(`tab=` in `sources.cfg`), or on Play; on Games while no release is imported.
Mouse, keyboard and gamepad all work: the d-pad or stick (or the arrow keys,
and Tab) moves between the page's buttons and Play/Quit, A (Enter) presses,
B (Escape) quits, Start plays, and LB/RB (Page Up/Page Down) change the page;
on Credits, up and down (and the wheel) scroll the page.
Folders, disc images and saves are picked in the system's file dialog, which
needs a mouse or keyboard. Importing the PC CD copies its packs (out of
`HWVX.cab`) and its movies, which the PC game only ever read from the disc,
into a `pc` folder in the save folder; an installed copy may have no movies.
The PC movies (Bink, `.bik`) and the PS2's (MPEG-2, `.pss`) play through
FFmpeg 6 to 9 when it is installed (libavformat, libavcodec, libavutil, loaded
at run time, never linked; `HWVX_FFMPEG_DIR` names the folder to look in);
without it they are skipped.
Importing a PS2 disc image copies its `XPS/ENGLISH` into `ps2` (or `ps2beta`
for the prototype's).
Your choices are kept in `sources.cfg` in the save folder. On start the game
uses, in order:

1. `--data PATH` (the image, or the folder), without the launcher;
2. the release chosen in the launcher;
3. on the first run, an `.iso` or a `files/` folder next to the program (on
   macOS also next to the `.app`), in `orig/` in the current folder, or in the
   save folder (and the place used before the launcher, `datadir.txt`); on
   Android in `Android/data/io.github.alaxend0l.hwvx/files/` (or a `files/`
   folder in it) and `/sdcard/HWVX/` (the second needs "All files access",
   which the app asks for);
4. on desktop, the launcher, to import one.

```sh
./build/hwvx --data "/path/to/Hot Wheels - Velocity X.iso"
./build/hwvx --data /path/to/files
```

The other releases' data works too, as a folder (not a disc image): the PC
release's install folder (the `.xpc` packs next to `HW_share.xpc`), or the PS2
disc's files (the folder holding `XPS/ENGLISH/`, or `XPS/ENGLISH/` itself; the
`.xps` packs). Each pack is converted to the one layout the port draws as it
loads (`src/game/Port_Data.c`; PS2: `Port_PS2.c` and `Port_Geometry.c`):
the PS2's geometry is drawn without back-face culling (some of its strips are
wound the other way) and its shadow volumes are off. Its movies (`.pss`) play
through FFmpeg like the PC's, with their audio track (Sony's `SShd`/`SSbd`
PCM, which FFmpeg doesn't see) read by `src/port/pss.c`; they are shown as
decoded (720x480 to 4:3, not deinterlaced: the few frames flagged interlaced
show no combing).

Options: `--data PATH`, `--scale N` (window = 640×480×N), `--window WxH`
(any size and shape), `--fullscreen` or `--windowed` (either overrides
`graphics.cfg`), `--renderer NAME` (this run only; `auto` too),
`--res-scale N` and `--prompts NAME` (this run only; below).

`--gc-air-camera` (or `HWVX_GC_AIR_CAMERA=1`): the GameCube/PS2 trigger orbit camera. An
event's orbit around an object ends, and the camera goes back to the car, as soon as the
player's car is tipped past 60° with its wheels down or stuck (after a jump or a roll).
Default: the PC's orbit, which runs until the event's script moves the camera on.

`--pc-pan` (or `HWVX_PC_PAN=1`; `HWVX_PC_PAN=0` forces the default): the PC release's stereo pan, also
the launcher's Settings row Stereo (`stereo=pc` in `graphics.cfg`), which these override. The PC pans each sound with
DirectSound, dropping the far speaker by up to 65 dB for a sound at the side (music channels
hard left/right); the GameCube and PS2 use an equal-power table that keeps the speakers within
about 10 dB. Default: the GameCube/PS2 pan. Centred sounds play the same either way.

Resolution: the game renders at the window's size and shape, and the window
can be resized. On a screen wider than 4:3 the 3D view widens to fill it while
the HUD and menus keep their 4:3 layout in the middle (taller screens work the
same way vertically). Split screen fills the window too: each view is widened
as one view is, and each player's HUD is laid out in its own view (centred in
it, its sides at the view's edges; the original game's 10-unit offset toward
the screen's middle lines is gone, at 4:3 too). The resolution scale (Settings >
Display, `resscale=`; `HWVX_RESSCALE` below) renders at 0.5x-2x the window. Options → Graphics (a menu the
port adds) picks a resolution from the display's modes and windowed or
fullscreen; it is applied when you leave that menu and kept in `graphics.cfg`
in the save folder. It also has Gamma and FOV bars, which take effect at once. Command-line options override it.

The menus match across the three releases' data: every main menu has One Player,
Multi-Player, Load Game, Save Game, Options, Extras and a way out with a confirm
screen - "Quit Game" (the game's own Confirm Quit screen) on GameCube and PS2 data,
the PC's own "Exit to Desktop". Options has Graphics everywhere, and Multi-Player
opens Online or Local. The PC release has no multi-player screens at all; the port
builds them from its One Player screens, with a two-player split car select made
of two strips of its car select. The PC's data has no multi-player drag race
worlds, so on it Multi-Player offers Battle (and Online Joyride) only. All of it
is built from the loaded release's own menu data at load time, nothing taken from
another release (`src/game/Port_Menu.c`; `docs/menus/README.md` in the editor
repository has what each release's menus are).
`mainmenu=original` in `graphics.cfg` (or `HWVX_ORIGINAL_MAINMENU=1`) keeps the
main menu exactly as the release has it - on GameCube and PS2 data without Quit
Game (close the window to quit), on PC data without Multi-Player, and with
Multi-Player going straight to the game's own screen; the other menu changes stay.

Options also has **Handling**: Normal, or PC Mode 2, the PC release's third car
handling (`CarAInfo.driveMode` 2), which its code has but no car in any release's
data uses and no release lets you pick. In it the gas runs up through the gears
with a kick on every upshift, the brake slows to a stop, Brake held at a standstill
reverses (a port addition: none of the controller layouts has the mode's own reverse
button), the power slide button is a handbrake, steering follows the stick at once
but less the faster you go (none from about 180), turbo never runs out, and the AI's
cars drive the same way. It is kept in the save with the other settings; demos and
online play always use the cars' own handling (`src/game/CarA_HW.c`).

Battle Options (One Player's and Multi-Player's) starts with Gadgets on **Random**
and Item Respawn on, and has a **Weapons** row: a screen listing the item select's
12 weapons, each On or Off (six a page, a Page row). Where a battle rolls a random
weapon it picks among those left on; a spawn point whose every weapon is off stays
empty; weapons a level sets itself (Gadgets: On) are never filtered. The choice is
kept in `battle.cfg` beside `graphics.cfg`; online, the host's applies to everyone
(`src/game/Port_BattleItems.c`, the screens in `Port_Menu.c`).

A Battle now holds 32 cars at once: the Opponents row goes to **31** and the Score
row's kill target to **99** (`PORT_AI_MAX`, `Port_BattleAI.h` - every extra store is
appended after the retail pools, which keep their offsets, so the layout asserts
hold; the world's last AI spawn tile repeats to fill the round's tiles). Each AI
tile takes a different car, dealt from a shuffled content registry - 33 retail
cars, 36 on the prototype ISO (`State_ProgressionManager.c`) - and every car, the
level's own tiles and the repeats alike, follows the level's start-line hold and
go release (`ActionVehicleChangeControl`, `Port_BattleControl.c`) and stops again
when the round is over. The round screen pages its four rows through all 32
players, 3 s a page, as the online summary pages players 5-8
(`Port_RoundScreen.c`). Over 8 cars the substep budget and the fall guard are
implied (`src/game/ThingManager.c`, `Port_FallGuard.c`; the ceiling study is
`docs-pending/battle-car-ceiling.md`).

Saves: there's no memory card on PC, so the GameCube's card screens are
skipped: the startup card check, the Slot A/B picker (saves always go to the
save file), the "do not touch" loading/saving notices and the card warnings
(error screens still appear if loading or saving fails). The most recent save
loads at startup, and leaving Options after changing a setting autosaves over
the save in use (or makes one) instead of reminding you to save.

JSON saves (`HWVX_SAVES=json`, off by default for now): the game's save goes
to `<pref>/saves/default/hwvx.json` instead of the emulated memory card, as
readable JSON keyed by id (`"base://HW_Cars/car_5": {"unlocked": true}`), so
saves survive content being added or renumbered (docs/xdl-format §11 in
HWVX-X-FILE-EDITOR). Each write goes to a `.tmp` file first and is renamed
over the save, so a crash leaves the old save whole; the last five saves are
kept (`hwvx.1.json` newest ... `hwvx.5.json`), each ending in a sha256 line.
A save that won't parse or fails its hash is skipped for the newest good
backup, with a line in the log; nothing is reset. You may edit a save: delete
its sha256 line afterwards, or it reads as damaged. The first time, an
existing `memcardA/hwvx.sav` is imported (and kept). The game's Delete moves
the files to `saves/default/deleted/`. Code: `src/game/Port_Saves.c` (the
store), `Port_SaveFormat.c` (the format), `Port_SaveIds.c` (index to id);
`tools/savetest.c` tests it.

Importing saves from any release: the launcher's Saves page, **Import saves...**, takes
one or more files and shows what they would add before anything is written:

| release | files |
|---|---|
| GameCube | Dolphin `.gci` exports (`GHWE78` `hwvx`), raw card images (`MemoryCardA.USA.raw`), the port's own `memcardA/hwvx.sav` |
| PC | `My Documents\VelocityX Saved Games\velocityX` (no extension: pick "All files") |
| PS2 | PCSX2 card images (`.ps2`), the save file `BASLUS-20412` itself, `.psu` exports; not `.max` (Action Replay MAX: export as `.psu`) |

Each save goes into your save of the same name, else into a free slot as a
new save. Nothing is taken away: an unlock in either counts and the higher
value wins; the script values come as a set from whichever save is further
on; your save's name, chosen car and settings stay. The PC and PS2 start with
cars 0-2, which a GameCube player gets from the GBA link, so the preview
leaves them out unless you tick "Add cars 0-2 too". "Saves:" picks one save
only. The files you import are only read, and your save before the import is
kept as `hwvx.1.json`. Code: `src/game/Port_SaveImport.c`; tested by
`tools/saveimporttest.c` with the example saves of all three releases.

Renderers (`--renderer`): through SDL_GPU `d3d12` (the default on Windows),
`metal` (the default on macOS) and `vulkan` (the default on Linux and
Android), and `opengl` (OpenGL 3.3 core). The launcher's Settings > Display >
Renderer keeps a choice in `graphics.cfg` (`renderer=auto|opengl|vulkan|metal|d3d12`),
listing Auto and the renderers that start on this machine (OpenGL when a 3.3 core
context can be made, an SDL_GPU driver when SDL finds a device for it; Vulkan on
macOS only with MoltenVK installed, e.g. `brew install molten-vk vulkan-loader`).
`--renderer NAME` or `HWVX_RENDERER=NAME` wins for one run and is not saved. A
renderer that can't start (no driver for it, an old GPU) falls back to Auto, then
to OpenGL (none on Android), with the reason in the log. CMake's
`HWVX_DEFAULT_RENDERER` builds in another default for Auto.
F11 or Alt+Enter toggles fullscreen. Saves go to SDL's per-user preferences
folder (`memcardA/*.sav`, or `saves/` with `HWVX_SAVES=json`);
`HWVX_PREF_DIR=dir` uses another folder for everything kept there (saves,
`graphics.cfg`, `sources.cfg`, the `.xdl` cache), for testing.

Controls: any SDL-supported gamepad (A/B/X/Y by position, triggers = L/R,
right shoulder = Z), or the keyboard as player 1, with the PC release's
controls (recovered from its executable, see `src/game/Port_Keyboard.c`):
Up accelerate, Down brake/reverse, Left/Right steer, W/S stunt flip
forward/backward, A/D strafe/stunt roll, Shift power slide, Space fire,
Ctrl change weapon, ` (grave) change camera, Escape pause. In menus: arrows,
Enter to accept, Escape to go back, X for the X button (stats).

Button prompts follow the device (Button prompts in the launcher's Controls,
`prompts=` in `graphics.cfg`, `--prompts NAME` or `HWVX_PROMPTS=NAME` for one run:
`auto` (default: the controller or keyboard last pressed, per player), `original`
(the release's own art), `xbox`, `ps` (or `playstation`), `switch`, `keyboard`).
Auto follows the device last pressed on each port (a button, or a trigger past
half way; sticks don't count); port 1 shares the keyboard and the first pad, and
before any press shows the first pad if one is connected. A pad's style comes
from its type (PS3/4/5 → PlayStation, Switch Pro and Joy-Cons → Switch, a
GameCube adapter → Original, others → Xbox), and each glyph is the label SDL
gives the button the game reads (confirm SOUTH, back EAST, details WEST), so a
Switch pad shows B for confirm. In split screen each interface follows its own
pad; the menus, read by every pad, follow the device last pressed anywhere. The
release's atlases are recognised by a perceptual hash when a pack loads, and
the three cells interfaces show are swapped at draw time
(`src/game/Port_Prompts.c`); the controller page's pad picture stays. Tests
that compare frames pin `HWVX_PROMPTS=original`. The glyphs are
"The Meritite Union's Input Prompts" (CC0; `assets/prompts/README.md`);
`xdlrs prompts inventory GC PC PS2` lists the releases' atlases and every
interface that shows them.

Mouse steering, the PC release's (off by default: turn it on with Mouse
steering on the launcher's Settings page, `mousesteer=on` in `graphics.cfg`,
or `HWVX_MOUSESTEER=1`; `=0` turns it off): in a race the mouse is captured
and steers as the PC's did - a move of more than 4 pixels in a frame (at 60
FPS; scaled at other rates) pushes the stick fully that way (101) for that
frame, left/right steering and up/down the stunt flips - and the left button
is the pad's A, the right X (gas and brake in the default controller layout).
There is no sensitivity setting, as on the PC. The mouse is let go in menus,
in the pause menu, during mission screens and when the window loses the
focus; demos and input playback ignore it. Testing:
`HWVX_MOUSE_INJECT="dx,dy,btn*frames;..."` plays mouse moves and buttons
(`-`, `l`, `r`, `lr`) from the first frame the mouse is captured, without
taking the real mouse (`src/port/pad.c`).

The substep budget (off by default: Substep budget on the launcher's Settings
page, `substeps=on` in `graphics.cfg`, or `HWVX_SUBSTEPS=1`; `=0` turns it off;
and on by itself in a round with more than 8 cars, which is more than a retail
round has - its four player slots with its three AI
opponents, or one player with the six AI tiles a Battle world offers) is for
how the original's frame loop shares its work: a frame is advanced in
sub-steps, one contact settled per sub-step, and the release caps a frame at
102 of them for the whole world. One car clipped out of bounds - or a pile-up
- spends those 102 on its own zero-time contacts, and the frame ends for every
car at once: all cars stop moving while the loop keeps running (a jam like the
Atom Blaster launch, `docs-pending/atom-blaster-oob-jam.md`, scaled to a
Battle: `docs-pending/battle-car-ceiling.md` measured 598 of 3,000 frames
running out at 15 AI). On, each thing gets its own 12 contacts - the same
share the release's 102 gives each of its 8 cars - and the frame's shared cap
becomes 12 times the things that move, so a wedged car spends only its own
share and every other car keeps its sub-steps (`src/game/ThingManager.c`).
Off, the collision code is the release's exactly, which is what the attract
demo and the frame-identical tests run against.

The fall guard (off by default: Fall guard on the launcher's Settings page,
`fallfix=on` in `graphics.cfg`, or `HWVX_FALLFIX=1`; `=0` turns it off, and the
same more-than-8-cars rule as the substep budget) is for the other half of the same
glitch, and for a hole that is in the original game on its own. The only way
the game brings a car back is a record in the level's data: a Teleporter with
flag bit 4, a "kill plane", is one height and a destination, and a car below it
takes its damage and is moved. Half the worlds have none - Underworld has no
teleporters at all, and neither do five of the Battle arenas - and below the
terrain grid there is nothing to stop a car: the grid answers a square outside
itself with an empty cell. So the car falls, with gravity added every frame and
no terminal speed anywhere, and since its health never reaches 0 nothing
releases it and no respawn timer starts: it falls for the rest of the round
with the camera behind it. On, a car below the bottom of its world's collision
grid, or 10,000 units from its centre (the distance the game's own plane code
calls gone), is put back on the tile it started from: stopped, damaged by 100 as
a plane would (never below 1, so it is never a kill for the other side), its AI
path dropped so it finds a new one. The line is placed 256 units under the
lower of the world's terrain bottom and its own lowest kill plane, so the
levels that do have a plane keep using it - in one of them (world3l3) the plane
sits 568 units below its own terrain grid, which is why the terrain alone is not
enough. Checked over all 57 worlds of the release:
no start tile or nav point sits below the line, the tightest being 245 units of
clearance (`bat7_l1`). `src/game/Port_FallGuard.c`.

## Layout

| Path | What |
|------|------|
| `src/game/` | Game sources imported from the decomp, patched for portability |
| `src/game/include/game_protos.h` | Generated: one prototype per game function |
| `src/game/include/Thing.h`, `Collision.h`, ... | Shared game structs (see "Game structs") |
| `src/port/` | Platform layer replacing the Dolphin SDK |
| `src/port/port.h` | Fixed-width types, endian helpers, 32-bit handles |
| `src/port/sdk.h`, `gx.h` | The SDK API surface the game uses |
| `src/port/gx_render.h` | Renderer interface; `gx_gl.c` (OpenGL) and `gx_sdlgpu.c` (SDL_GPU) implement it |
| `src/port/net.h`, `net*.c` | Online play transport (see "Online play"), driven by `src/game/Port_Online.c` |
| `src/port/shaders/` | Shader sources (GLSL), shared by every renderer |
| `src/port/gx_shaders.h` | Generated: the shaders as GLSL, SPIR-V, MSL and DXIL |
| `tools/` | Import and rewrite scripts (below) |

## Porting notes

### 64-bit hosts: pointers in 4-byte slots

The game stores pointers in 4-byte fields everywhere: asset files are loaded
as raw blobs with 32-bit pointers patched in place, and code walks structs by
byte offset (`*(u8 **)(car + 0x2C)`). On 64-bit hosts a pointer no longer fits,
so such slots hold a **handle** instead:

- memory from the game heap: `0x80000000 + offset` into the port's arena
  (so alignment arithmetic on the value still works, as on the GameCube);
- anything else (statics, functions, host objects): an entry in a registry,
  allocated on first use.

Conversions are explicit in the code:

| Macro | Meaning |
|-------|---------|
| `PTR(h)` / `HND(p)` | handle → pointer / pointer → handle |
| `P(Type, h)` | typed `PTR` |
| `SLOT_LOAD(T *, addr)` | read a pointer from the 4-byte slot at `addr` (was `*(T **)addr`) |
| `SLOT_STORE(addr, p)` | write a pointer into the slot at `addr` |
| `PTR32(T)`, `FPTR32(R, (A))` | a pointer *field* in a game struct (4 bytes) |
| `GETP(x->f)` / `SETP(x->f, p)` | read / write such a field as a typed pointer |

`PTR32` fields are unions, so any use that bypasses `GETP`/`SETP` (pointer
arithmetic, comparison, assignment) is a compile error rather than silent
integer math on a handle.

The build makes `-Wint-to-pointer-cast`, `-Wpointer-to-int-cast` and
`-Wint-conversion` errors, so every place that squeezes a pointer into an
integer, or the reverse, has to go through these.

### Game structs instead of offsets

The decomp reaches into objects by byte offset (`*(u32 *)(thing + 0x74)`).
Those are being replaced by structs in `src/game/include/`, one shared
definition per object, with `_Static_assert` on every known offset so a
wrong layout fails to compile:

| Header | What |
|--------|------|
| `Thing.h` | `Thing`, the 0xAC-byte header of every game object (velocity, transform, flags, slaves, vtable, list links); `ThingVSlot` + `THING_VFN` for vtable calls; `DebrisParams` |
| `Collision.h` | `CollisionOBox` (the pooled oriented box), `CollisionInfo` (a contact) |
| `ItemThing.h` | pickups: `ItemThing`, `ItemRecord`, `ItemParams` |
| `CarA.h` | cars, players, `MotionState`, cameras |
| `World.h`, `Trigger.h`, `ThingManager.h` | the world (tiles, teleporters, volumes, quads), triggers/actions, thing pools |
| `AI.h`, `Nav.h`, `Creature.h` | AI drivers, nav points, creatures |
| `Projectile.h`, `Debris.h`, `AttachThing.h`, `Destructible.h`, `KeyState.h` | weapons and effects |
| `Interface.h`, `Particle.h`, `WildCard.h` | menus/HUD (interfaces, their objects and definitions), particles, wildcard racks |
| `Gfx.h` | render window and state, geometry, queued 2D rectangles (`GDLRect`) |

Conventions:

- An object kind embeds the header as its first member: `Thing base;`
  (`Destructible`, `ItemThing`, `TracerThing`...); pass `&x->base` (or the
  object itself) where a `Thing *` is wanted.
- The world transform is `Vector4 mtxRows[4]` inside `Thing` (a `Matrix4`
  member would pad the struct to 0xB0); use `THING_MTX(t)` for the matrix and
  `t->pos` / `t->axis[i]` for its rows.
- Vtable calls: `THING_VFN(t, THING_V_MOVE, void (*)(Thing *))(t)`, not
  `SLOT_LOAD(void *, vtable + 0xC)`.
- Name a field only from what the code does with it; keep `unkXX` / `padXX`
  (with the offset in the comment) when that isn't clear. Note quirks of the
  original rather than fixing them, and mark deliberate deviations with
  `port:` (e.g. a value the original read from an uninitialised register).
- After changing signatures, regenerate `game_protos.h`
  (`hwvx-decomp gen-protos`).
- After giving a pointer field a struct type, run `hwvx-decomp check-ptr-offsets`:
  leftover `GETP(x->field) + 0x24` byte offsets would now step whole structs
  (this caused an integer division by zero, SIGFPE on x86 Linux, that ARM64
  silently ignores; `-fsanitize=integer-divide-by-zero` catches those on a Mac).
- `hwvx-decomp offsets-to-fields` rewrites a function's byte offsets into field
  accesses from the layouts clang computes (`-Xclang -fdump-record-layouts`);
  read its diff, since it trusts the variable types it is given.

Status: every game file uses structs. `hwvx-decomp check-ptr-offsets --bytes`
lists the byte offsets still used as struct accesses; it reports only
`data_gen.c` (generated tables) and `Port_Swap.c` (which walks raw big-endian
pack data on purpose). Some globals are still declared as byte arrays in
`data_gen.c` and given their type by a `#define` in the function using them.

Shared layouts live in the headers: `Thing.h`, `CarA.h` (cars, players),
`Motion.h` (animated models and `MotionState`), `World.h`, `Collision.h`,
`AI.h`, `Creature.h`, `Gfx.h` (render window and state, geometry),
`Shader.h`, `Voice.h`, `IT.h`, `SoundSequence.h`, `Interface.h`, and the
rest of `common.h`. Before writing a local `typedef struct` view of an
object, check whether one of them already has it.

Restructured functions no longer match the decomp text, so
`hwvx-decomp import --merge` will conflict on them; resolve those by hand.

### Big-endian data

GameCube data is big-endian. Loaders byte-swap known formats on load
(`BE16`/`BE32`, `Port_SwapArray*` in `port.h`). Sound samples are kept in
host order whichever release they come from: the GameCube's PCM16 sound
effect and song-bank samples are swapped as their pack loads, the PS2's
SPU-ADPCM ones decoded to PCM16 (`src/game/Port_Data.c`, `Port_PS2.c`), and
the mixer reads plain `s16` from ARAM.

### Threads

GameCube threads are cooperative on one CPU and the game relies on that. Each
OS thread is an SDL thread, but game code runs under one "giant lock" that is
released only where a GameCube thread would block (vsync, DVD, messages), so
the streaming loader runs while the main thread waits for retrace, as before.

### Menu rows, options and code variables

Menus are data: an `InterfaceHeader` with its objects, variables and events
lives in a pack, and `InterfaceManager` runs it (`src/game/include/Interface.h`
documents the structs, `InterfaceManager_Update` is the frame loop). A port
screen is a *copy* of that table made when the interface is created
(`Port_MenuPatch` ← `InterfaceManager_Create`, `src/game/Port_Menu.c`): the
pack is mapped read-only, nothing may be edited there.

A selectable row (Difficulty, Sound Mode, Music, SFX, ...):

- objects `label`, `value`, `arrow left`, `arrow right`; in the Options screen
  (40 objects) they start at 19, 23, 27 and 31, so row *n* is at
  `19 + 4*n` and its value at `20 + 4*n`. Difficulty/Sound are label text +
  value text; Music/SFX are label image + value image.
- `record` (`IfaceRecord`) drives selection: `id`, `next[4]` =
  up/down/left/right (0: stop there, the port re-rings these when it respaces
  rows), `steps`/`numSteps`, `events`.
- d-pad in `InterfaceManager_Update`: presses at 1532-1535, `steps` applied at
  1537-1568 (`vars[step->var]` += `val[dir]`, or = when `set[dir]`; wrapped
  into the variable's min/max at 1561-1564), then variables whose code variable
  id is `0x1F6` are re-read from the game settings (1569-1590), then the
  record's events run (1607), then `next[]` moves the selection (1624+). Left
  and right never move the selection on this screen: they change the row's
  value, either through a step (Difficulty: `var 0`, Sound: `var 3`, both
  `val = {0,0,-1,1}`, `set = {0,0,0,0}`) or through the event itself
  (Music/SFX: no steps, four events - 13 and 14 each have a def of type `0xB`
  plus a def of type `0x16`/`0x17` whose `delta` (-10/+10) changes the volume
  code variables `0xCF`/`0xD0`).
- events: event types 13/14 are the left/right presses and 15 is A; each
  event's def says what happens. Def type `0xB` runs the action list its
  `target` points at, and `IfaceActionList` type 2 with an `IfaceCodeVar`
  writes the row's variable into a game code variable - which is how the
  Graphics rows apply their setting.
- variables (`IfaceVarList`): Options has 4 - 0 difficulty (code var 200/0xC8,
  min 0 max 3), 1 the selected row (type 3, min 1 max 6), 2 type 1 / update 0
  (code var 106/0x6A), 3 sound mode (code var 214/0xD6, min 0 max 1). The port
  appends 4 = vsync and 5 = max fps by cloning 3, and `SetCodeVar` retargets
  the code var id and min/max - every row whose value is a variable needs
  that, not only the row whose events are rewritten, because both the creation
  sync (1491-1531) and the step wrap read it.
- the value shown: `IfaceText` with `listMode` 1 shows
  `GETP(list->texts)[vars[list->var]]` (clamped, 3349+), so a row can display
  names the port made up - `Port_GfxOptionName` - as long as the object is
  `type = IFACE_DEF_TEXT`, `role = 9`. The gate at 3349 wants the *live*
  `kind == 5` (`IFACE_KIND_TEXT`, which `InterfaceManager_AddObject` gives a
  def of type 1) and `listMode == 1`; the string is only re-set when
  `idx != obj->listIndex`, which starts at -1, so the first update always
  shows the list entry.
- how an object comes to life (`InterfaceManager_AddObject`, 591-752, run for
  *every* def of the header including hidden ones): def type 0 -> `kind`
  0/2/1 by `sub->type` (plain image, geometry, texture anim); def type 1 ->
  `kind = 5`, `data = sub`, `fontId = InterfaceManager_AddFont(sub->font)`
  and the initial text from `sub->strings`. `AddObject` dereferences
  `def->anim` unconditionally (633) - a def with a null anim kills the
  interface. `IFACE_DEF_*` and `IFACE_KIND_*` are different enums; text is
  def 1 but kind 5.
- the Music/SFX value objects (28/32) are `type = 0` images with role
  103/102, and for those roles the engine ignores text entirely: it fetches
  code var `0xD0`/`0xCF` (3269-3275) and uses it as the animation delta that
  stretches the bar. To make such an object show text, copy the Display row's
  value object (24: `role = 9`, `type = 1`) - anim (in the port's `AnimCopy`,
  with the position key raised to the new row height), `stateIndex`,
  `states`, `anchor`/`anchorX`/`anchorY` - or the text lands in the wrong
  place and colour. The pack's own shapes (dumped over the blob with
  `tools/xgc_inspect.py`, since removed; git history keeps it): 24 role 9 text, active 0, 2 states (type 0 and 1),
  `anchorX = 1`; 28 role 103 image, 1 state, a 2-key scale track whose first
  key is `(0.0, 16.0)` - the bar starts at width 0 and the engine stretches
  it by the volume - `anchorX = -1`; 32 role 102 image, 2 states (type 0 and
  **2**); all three `stateIndex = {-1 x6}` and condition lists
  `type = 1, count = 0` (no conditions: always visible), while the arrow
  defs (25/26/29/30/33/34) each carry one `type = 1` condition whose `value`
  is the row's record id - arrows that only show for the selected row.

Pack offsets, if the tables need re-deriving: menu pack `HW_IPack.xgc` entry 5,
main menu header at blob `0x6ECC60` (26 objects), Options header at blob
`0x85BB40` (40 objects, vars at `0x85DE20`); find them again by searching for a
header with 40/26 objects whose object 16/10's text is "Controller"/"Main Menu"
(`tools/xgc_inspect.py` did that search; it was removed, git history keeps it).

The Gamma and FOV rows keep the volume look instead: `AddBarRow` copies the pack's
Music row (objects 27-30) to objects 40-47 of the Graphics screen, with its bar.
The bar's role (`PORT_ROLE_GAMMA_BAR`, `PORT_ROLE_FOV_BAR`) says which code variable
stretches it, as 102/103 do for the volumes; the 0x16 events become
`PORT_EVENT_SLIDER`, whose `id` is that code variable (`delta` stays -10/+10, clamped
to 0..100); and the arrows' conditions get the row's own record id, or they would
only show on Music's. The bars take effect at once and are saved in `graphics.cfg`
with the rest. Gamma is a power on each colour in the display copy
(`present.frag`, `GL_DrawGamma`), so it covers everything but `HWVX_DUMP`'s frames;
FOV scales the view of the driving camera, `Camera_UpdatePosition` mode 30, leaving
scripted shots alone.

The volume fix for the two cloned rows lives in `SetActions`: every event def
of type `0xB`, `0x16` or `0x17` is retyped to `0xB` with `delta = 0` and
`target` the port's own action list, a row whose copied record had no step gets
a port-owned `IfaceStep` (`var = 4`/`5`, `val = {0,0,-1,1}`, `set` all 0), and
`SetCodeVar` covers vars 4/5 (`PORT_CODEVAR_VSYNC`/`PORT_CODEVAR_MAXFPS`,
max = option count - 1), so left/right there can no longer move the volume
code vars `0xCF`/`0xD0`. Verified in the menu: the rows cycle, up/down rings
the four rows, and leaving the screen applies and saves - correctly even after
the screen was closed and reopened, because the live vars and code vars stay in
step across the reload, and `vsync=`/`fps=` in `graphics.cfg` survived the next
launch.

The blank Max FPS value that preceded that is kept as a caution. The row
rendered empty although its def matched the working VSync row's shape exactly;
dumping the *live* `InterfaceObject`s - at creation and every 120 frames,
instead of re-reading pack data - showed the object perfectly healthy (kind 5,
role 9, visible, right position, colour and list index, the list gate firing)
but every string it picked was NULL. `SetObjectText` treats a NULL string as
empty text, `len 0`, without complaint: a row that lays out right yet shows
nothing is a resolved-string bug, not a def bug. The bug was one line in
`FpsNames()` - it formatted the names into static buffers but never pointed the
returned array at them.

Feature B - frame rates past 60 - needs no motion compensation after all.
The cap on the Max FPS row was the port being cautious: before the pacing was
measured it was not known how much of the game assumes one frame is a 60th of a
second. A survey of every delta-time consumer settled it: the car physics,
steering and stunts integrate through `g_fDeltaTimeSec` (CarA_HW.c), particles,
keyframe animation (`ExtractKeys.c`: every track advances `time += dt` in ms),
audio fades (AudioManager.c), the interface's timers and input repeat
(InterfaceManager.c) and the THP movie player (wall-clock: `thp.c` derives the
due frame from `SDL_GetTicksNS()`) all follow whatever delta the frame loop
gives them. `g_iDeltaTime60th` is fed but has no consumers. So `vi.c` just
paces at the chosen rate now, and the choices above 60 work: what the drawing
cannot fit in the shorter budget is dropped, not speeded - a 120 FPS choice on
a frame that costs 8.3-9.9 ms of work lands near 100, `graphics.cfg` still
remembers the choice. Measured: `--fps 120` gives 110 FPS while the work fits
8.33 ms and then drifts to ~98 with the game delta at ~8.8 ms; 30 and 60 are
unchanged. Watch list for anything a survey cannot see: gameplay feel at 144
and 240 (the integer-ms timers truncate harder as the delta nears their 1 ms
floor) and any logic that counts frames rather than time.

### Online play

Work in progress: Drag Race, Battle and Joyride play over a network, weapons and pickups
included. In Joyride, a world's key and gears count for every player. One host and its clients, each connected to the host only,
up to 8 players in Battle and Joyride, 4 in Drag Race (its worlds have the retail grid of 4;
the host can't start one with more, and the mode screen says why). One host to connect to,
because a Cloudflare tunnel only takes connections to the host. The retail game has 4 player
ports; online, players 5-8 start at spawns nobody has (so 4 or fewer always use the retail
spawns), a Battle world's AI spawns, or spots of our own found from the world's collision for
the largest car; scripts naming all 4 player spawns name theirs too, and the round summary
shows them in turns in its four rows. Players whose
enabled mods differ (ids and versions) don't play together: the client leaves saying so.

Multi-Player now opens Online or Local; Local is the game's own screen (on PC data the
port's, see above). Hosting opens a
lobby, and the host's choices in the game's own menus bring everyone to the car select
(`src/game/Port_Online.c`, screens in `Port_Menu.c`). Online, every car, world and weapon
is open and nothing reaches a save. In a level each machine simulates its own car, and
the others follow its inputs and are pulled towards where it says it is. The world holds
after loading and each round reset until the host says go, and the host decides who
finished first. Not in yet: AI opponents (Battle Options hides the row online; its Weapons row stays, and the host's choice travels with the level setup) and typing an
address with only a controller. `HWVX_ONLINE_ADDRESS` fills in
the Connect screen, for testing with `HWVX_AUTOINPUT`.

The transport's API is `src/port/net.h`, the place to start reading: reliable messages, and "latest" ones where a newer message replaces
one not yet sent. All of it travels over WebSocket, the one thing a quick tunnel is
known to carry for a client without `cloudflared` of its own. A socket thread does
the waiting outside the giant lock, so connections live through level loads.

Tunnel Host runs the player's own `cloudflared` (next to the game, or installed: it isn't
shipped, and can't run on Android or inside the Flatpak; those can still join) and shows a
join code, `name-of-the-tunnel/CODE`; the room code is there because a tunnel's address is
public. Clients reach it by `wss://`, with mbedTLS (a pinned release, `CMakeLists.txt`) and
the public roots in `src/port/net_roots.h` (refresh them by hand when one nears expiry; the
old generator `tools/gen_net_roots.py` was removed, git history keeps it) as well as any the system
has. Measured limits of a quick tunnel, which
the constants in `net.c` and `tunnel.c` follow: a connection silent for about 125 s is closed, and
a new tunnel's name can fail to resolve for over 80 s if looked up in its first few
seconds, so hosts should wait about 15 s before showing it and clients keep retrying.

Tests need no game data or window, and link only the transport:

```sh
cmake -S . -B build-tests -DHWVX_TESTS=ON && cmake --build build-tests --target nettest
build-tests/nettest selftest     # protocol code, no sockets
build-tests/nettest e2e          # a host and clients as separate processes
```

A whole session on one machine: `tools/online8_test.sh BUILD DATA OUT battle|drag|joyride`
runs one game as host (`HWVX_ONLINE_TEST`, see `Port_Online.c`) and 7 `netbot` clients
(`tools/netbot.c`), and fails on a crash, a desync of the cars or scores, or a missing round.

`HWVX_NET_SIM` makes any session's connection bad, for example
`HWVX_NET_SIM=lat=40,jitter=20,loss=1,stall=200,bw=64` (see `src/port/net_sim.c`). For two
machines, run `nettest host PORT ROOM PEERS SECONDS` and `nettest client ADDRESS ROOM
COUNT SECONDS` (see `tools/nettest.c`).

`tools/net_hostile.py` checked that a host (run under sanitizers) closes or refuses each protocol
violation and still serves a normal client afterwards, and `tools/net_tunnel_check.py` talked to a
host through a real tunnel; both were removed (git history keeps them). Test optimized builds as well: a masking loop once passed
at `-O0` and failed at `-O2`.

## Tools

The decomp tools are one Rust program, `hwvx-decomp` (`tools/decomp`; build it with
`cargo build --release --manifest-path tools/decomp/Cargo.toml`, it lands in
`tools/decomp/target/release/`; `hwvx-decomp` with no arguments lists the commands).
Run in this order on freshly imported sources (each is idempotent):

1. `hwvx-decomp import`: copy game files from the submodule, apply
   CodeWarrior → GCC syntax fixes. Won't overwrite existing files without
   `--force`.
2. `hwvx-decomp strip-sdk-decls src/game/*.c src/game/include/*.h`: drop the
   game's ad-hoc SDK/libc prototypes in favour of `sdk.h`.
3. `hwvx-decomp gen-protos --strip`: generate `game_protos.h` from function
   definitions and drop local re-declarations.
4. `hwvx-decomp slotify src/game/*.c`: rewrite raw pointer-slot accesses to
   `SLOT_LOAD`/`SLOT_STORE`.
5. `hwvx-decomp fix-casts BUILD_DIR`: wrap pointer↔integer conversions reported
   by GCC in `PTR`/`HND` (configure a build dir with
   `-DCMAKE_C_FLAGS=-fdiagnostics-add-output=sarif`, `ninja -k 0` it, repeat until 0 edits).
6. `hwvx-decomp fieldify src/game/*.c src/game/include/*.h`: pointer fields →
   `PTR32`, accesses → `GETP`/`SETP`; then repeat
   `ninja -C build -k 0 > build.log 2>&1; hwvx-decomp fieldify --revert build.log`
   until it reverts nothing (undoes same-named non-pointer fields).
7. `hwvx-decomp view-externs build.log`: where functions in one file declare
   the same global with different types (CodeWarrior allowed it, GCC
   doesn't), keep each function's type as a function-local view macro.
8. `hwvx-decomp gen-data`: C definitions for globals that exist only in
   the decomp's split data sections (needs the decomp built, for
   `build/HOTWHE/asm`). Pointer entries become handles at startup. With no
   arguments it regenerates `src/game/data_gen.c` for the names in
   `tools/gen_data_names.txt` (add a name when the link fails) with the port's
   `--raw`/`--hostptr`/`--bytes`/`--u16` choices; see `tools/decomp/src/gen_data.rs`
   for running it on other names.

Debugging aids:

- `cmake -DHWVX_SWAPCHECK=ON` (in its own build dir): every game read of pack
  data is checked against how it was swapped; mismatches are logged once per
  code address with the pack offset (`addr2line -e hwvx -f -i -p PC`).
- `HWVX_AUTOINPUT="700:start,+400:start,+150:a"` holds a button on
  controller 1 for 10 frames: `N:btn` at frame N, `+N:btn` once the game has
  gone N frames without reading the disc after the previous press (so
  loading times don't shift the script); `btn*N` holds for N frames
  instead of 10; a button ending in 2-4 is on that controller (`a2`), which
  then counts as plugged in;
- `HWVX_DUMP=dir` saves every 60th frame as a BMP; `HWVX_GXDEBUG=1` draws all
  geometry magenta with depth, blending and culling off.
- `HWVX_GPUDEBUG=1` creates the SDL_GPU device in debug mode (Vulkan
  validation layers, D3D12 debug layer) for the SDL_GPU renderers.
- Run with `stdbuf -oL` when piping the log, or it's lost on a crash.
- `HWVX_CHEATS=1` turns on every cheat (save data is left alone).
- `HWVX_SAVES=json` saves to the JSON store (`<pref>/saves/default/`, see
  Saves above) instead of the emulated memory card. `HWVX_PREF_DIR=dir` puts
  the preferences folder elsewhere, so a test run never touches your saves.
  `savetest` (built with `-DHWVX_TESTS=ON`; `ctest -R savetest`, or
  `./savetest OUT --gci FILE` to round-trip a GameCube save) tests the store:
  round trips, atomic writes, damaged saves, backups, import.
- `tools/run_test.sh BUILD DATA OUTDIR NAME SECONDS [VAR=value ...]` runs
  the game once for a test: deterministic, a fresh `HWVX_PREF_DIR`, frames
  and log in OUTDIR, force-killed after SECONDS; `FAST=1` adds
  `HWVX_NO_VIWAIT=1 HWVX_NO_VSYNC=1`, so the fixed steps run faster than real
  time (the frames are the same). E.g. `FAST=1 tools/run_test.sh build
  orig/gc/files t cs 10 HWVX_START=carselect HWVX_MENUDUMP=1`.
- `test_content` (`-DHWVX_TESTS=ON`, `ctest -R test_content`, about a second)
  checks the content registry against the GameCube data (`orig/gc/files` by
  the sources, or `HWVX_TEST_GC_DATA`; skipped without): each scenario a
  fresh game in a child process with a stub renderer, opened with
  `HWVX_START`, checked from its `HWVX_MENUDUMP` log: the retail car select;
  extra cars and items named, pictured and numbered after their alias; each
  mode's world select against its progression script; the Adventure screen.
  `./test_content <scenario>` runs one, `HWVX_TEST_VERBOSE=1` shows the log.
- `HWVX_MENUDUMP=1` also logs, per screen created, the lists it shows by a
  variable as patched (the car, item and world selects' pictures, names and
  paragraphs, with the variable's range: `menudump: lists of interface 2 ...,
  variable 4: 0..34`, then `names 35 (obj 75): 0 "Twin Mill 2*" | ...`), and
  the progression scripts' levels: checks on what a menu offers are greps.
  E.g. `HWVX_START=menu:mode=challenge HWVX_MENUDUMP=1`: the challenge
  select's tracks (names 39..56).
- `HWVX_HUDLOG=1` logs, in gameplay, each interface created with no owner
  (no player's HUD) and how the widescreen HUD rule sees it
  (`hudlog: no-owner interface, header id 0 (...), 5 objects: 0:k8/r0@0 ...
  -> left`): left or right moves as a whole, centre and MIXED stay. Its
  static counterpart is `tools/hud_scan.py --data DIR`, every interface of
  every pack by side, through the viewer's `interfaces` command.
- `HWVX_START` boots straight into a menu, select screen or race, skipping
  the intro screens and the menus before it (`src/game/Port_Start.c`: it
  finds the screens through the menu pack's own go-to events and opens them
  as the menus do; a race starts as the title's demo loop starts one):
  `menu:mode=M` the screen M's One Player row opens (the Adventure screen,
  the challenge or Joyride world select, the drag race or battle options);
  `worldselect:mode=M` its world (track) select, past the options;
  `carselect[:mode=M][,car=N][,world=W]` (N and I below: a number, or a mod's car or
  item by its `uid://` id); `itemselect` (through the car
  select, which picks car N as an A press would, so the item select shows
  it; starting at item I);
  `race[:mode=M][,world=W][,car=N][,item=I][,players=P]`. M is `adventure` (or
  `mission`), `challenge`, `drag`, `battle` or `joyride` (default), and for
  `race` also `mpdrag` and `mpbattle` (the multi-player progressions); W a level
  of the mode's progression script by world name (`bat2_l9`, `ch1_l2`,
  `world1`) or index; N and I car and item numbers; P (1-4) local players on
  ports 1-P, all with car N and item I as the split car select leaves them
  (split-screen tests, with `mpbattle` or `mpdrag`). With
  `HWVX_DETERMINISTIC=1 HWVX_NO_VIWAIT=1 HWVX_NO_VSYNC=1` a select screen is
  up in a few seconds.
- `HWVX_PROTO=off|cars|added|replace`: the PS2 prototype's import mode (the
  launcher's Games page, `proto=` in sources.cfg): its three cars of its own
  added; all 36 of its cars added (the others as "... (prototype)"); or the
  release's 33 cars loaded from the prototype under their own numbers, its
  three added. `HWVX_PROTO_DIR=<folder>`: the prototype (default: sources.cfg's
  `ps2beta=`). `src/game/Port_Proto.c`; `tools/proto_race.sh` races with it.
  `HWVX_PROTO_DEBUGHUD=1` (`proto_debughud=1` in sources.cfg): a prototype
  car's HUD keeps the prototype's x/y/z position readout (blank by default).
- `HWVX_IDS_LOCK=<file>`: the content registry's ids.lock (default: `ids.lock`
  in the preferences folder), JSONC: per kind (`cars`, `tracks`, `items`) a
  `uid://` id each with its `number`, `alias` (`base://HW_Cars/car_3`, the
  data it uses), `name`, `suffix`, `thumbnail` (a texture link), `unlocked`
  (in a new game), `active`. The game numbers entries that have no number
  (past every number given, `next`) and writes the file back; an entry keeps
  its number, `"active": false` keeps it reserved for content that's away
  (docs/xdl-format/README.md §10.5.1).
- `HWVX_LEVEL=<file>`: a level file (`tools/xdl_level.py compile`) applied to
  whatever level loads in the world it is made for (`src/game/Port_Level.c`);
  a mod's track brings one with `"level"` (docs-pending/mission-editor.md).
  `tools/level_test.sh BUILD DATA OUT` plays the sample level as a mod (world
  select, win, lose).
- `HWVX_WORLD=<folder>/world.jsonc`: a custom world (the superproject's
  `hwvx-x world demo|build`, docs/plans/custom-worlds.md) as a track over a
  base level (`"base"`, a track number): its own archive (`<folder>/<archive>.xgc`:
  one hub quadrant pack, one collision pack whose surfaces are the base's)
  composed over the base's world pack as it loads (`src/game/Port_World.c`);
  `HWVX_START=race:mode=joyride,world=<its id>` starts it (the base's mode:
  `battle`, `challenge`... for a base of those). None of the base shows,
  moves or plays: its placed objects, items, sky, movers (trains, spinning
  props), AI cars and routes, volumes, speakers, creatures, lights, weather,
  teleporter effects, and the script triggers and actions on any of them go
  (the log's `world: from the base level:` line counts them per kind); its
  rules, music, fog and surfaces stay. `HWVX_THINGLOG=N` (any level) logs the
  things alive by type every N frames.
  `tools/world_drive.sh BUILD DATA OUT NAME world.jsonc` drives it (GameCube
  data only for now). A world from a glTF: `hwvx-x world build PROJECT.jsonc
  OUT` (`tools/world-samples/ramp`: the generated demo as a glTF and its
  project file: scale, turn, materials to base textures and surfaces, start).
  `tools/world_pitch.sh BUILD DATA OUT NAME world.jsonc` measures how smoothly
  it drives: pitch spikes and terrain contacts per 100 units (`HWVX_CARLOG=3`).
- The editor's test drive (data browser, Level tab, F5): `HWVX_TESTDRIVE=1`
  raises the window, logs `testdrive: in the race` / `driving` and quits when
  the race is left for the menus; `HWVX_LEVEL_START=x,y,z,rotY` moves player
  1's start; `HWVX_START=race:...,world=uid://ID` starts a registered track.
- `HWVX_TEST_EXTRA_CARS=N` adds N cars past the data's (33 on every
  release), each loading a base car's pack (3, 4, ...) under its own number
  and id (`uid://hwvx-test-extra-car-K`); `HWVX_TEST_EXTRA_ITEMS=N` the same
  for items (packs 0, 1, ...). The car and item selects show them as the
  entry they alias with " (test)" after its name, and its picture, or the
  texture `HWVX_TEST_EXTRA_CAR_THUMB` / `HWVX_TEST_EXTRA_ITEM_THUMB` names
  (a link to a loaded pack's texture, `base://HW_IPack/interface_6/texture/70`).
  They start locked;
  `HWVX_TEST_UNLOCK_CARS=33,34` / `HWVX_TEST_UNLOCK_ITEMS=12` unlock them
  through the game's code variable as the first car / item select opens
  (autosaved). For testing the content registry (`src/game/Port_Content.c`:
  the car, track and item counts and unlocks, sized from the data; entries
  past the save struct's arrays persist only in the JSON save). Item
  numbers aren't `HW_Items` pack ids (its packs 16-79 are the AI's): an
  extra item loads the pack the registry maps it to
  (`Port_ContentItemPack`), so `HWVX_TEST_EXTRA_ITEMS=6` items 16 and 17 load
  packs 4 and 5.
- `HWVX_ORIGINAL_MAINMENU=1` keeps the main menu as the release has it (no
  port rows), `=0` the port's; overrides `mainmenu=` in `graphics.cfg`.
- `graphics.cfg` `movies=off` skips the movies, like the PC release's Disable
  Movies option (`HWVX_NO_MOVIE=1` or `0` overrides).
- `HWVX_FFMPEG_DIR=dir` loads FFmpeg for the PC and PS2 movies from `dir` only
  (`libavformat.so.63`, `libavformat.63.dylib`, `avformat-63.dll` down to FFmpeg 6's 60);
  a folder without it shows the skip (`ffmpeg: no FFmpeg 6-9 found ...`).
- `HWVX_HANDLING=2` (or `0`) drives with the PC's third handling mode (or the
  cars' own) whatever Options says; `HWVX_CARLOG=1` logs the player's car
  every 30 frames (handling, gear, rpm, wheel speed, speed, steering, turbo,
  flags, position), `=2` the AI's cars too, `=3` also the player's pitch and
  the terrain contacts (crease edges, box corners) every frame, `=4` each box
  corner contact with the plane it met. `tools/drive_test.sh BUILD DATA
  OUT NAME SECONDS [VAR=value ...]` runs a scripted drive (a race, the gas
  held, a turn) and prints that log: run it with and without
  `HWVX_HANDLING=2` to compare.
- `HWVX_SPLITSCREEN_LOD=gc` draws models one level coarser in split screen as
  the GameCube did (default: full detail, like the PC release; `graphics.cfg`
  `splitlod=full|gc`).
- `HWVX_RESSCALE=0.5..2` (or `--res-scale N`; any value in that range, not
  saved) renders at that times the window's size (`graphics.cfg
  resscale=0.5|0.75|1|1.5|2`, the launcher's Settings > Display; default 1):
  below 1x for weak GPUs, above 1x box-filtered down as supersampling.
  `HWVX_RESFILTER=nearest` (`resfilter=nearest`, no launcher row) shows a
  scale under 1x with square pixels. The render size is capped at the
  renderer's largest target (OpenGL: its texture/renderbuffer/viewport
  limits; SDL_GPU 16384), keeping the shape, logged once per window size.
  HWVX_DUMP frames and screenshots are at the render size; the data
  browser's embedded view is never scaled (it asks for the pixel size it
  shows).
- `HWVX_DETERMINISTIC=1` makes runs repeatable, to compare builds frame by
  frame: a fixed random seed (`HWVX_SEED=n`, default 1), a fixed frame step
  (`HWVX_FIXEDSTEP=us`, default 16667) instead of measured time, and world
  loads in one go. Background quadrant loads and sound still follow timing.
- `HWVX_GEOMLOG=1` logs, per pack, how the GameCube's or PS2's geometry was
  converted to the indexed layout (`src/game/Port_Geometry.c`).
- `HWVX_PS2CULL=1` (PS2 data) turns the PS2's strips to the GameCube's winding
  and culls back faces like the other releases, instead of drawing both faces;
  experimental: some faces end up the wrong way round and go missing.
- `HWVX_XDL_WRITE=1` writes every data pack and world quadrant as loaded and
  converted to a cache, one file per pack file:
  `<pref>/xdl/<gc|pc|ps2>/<file>.xdl` (`HWVX_XDL_DIR=dir` puts it elsewhere).
  `HWVX_XDL=1` loads packs from that cache where it has them, skipping every
  conversion (byte-swapping, geometry, PS2 textures and sound); a file whose
  source changed (size or modification time) is ignored. Step 1 of
  `docs/xdl-format` (HWVX-X-FILE-EDITOR); see `src/port/xdl.c`. Data folders
  only, not disc images.
- `HWVX_LOADTIME=1` logs how long each data pack and quadrant takes to load.
- `HWVX_HEAPLOG=1` logs the game heap's peak use (`heap 0: peak X of Y MB`, each MB) and the
  ARAM heap's (`aram: peak X of 15.98 MB, N of 1024 blocks`). `HWVX_ARENA_MB=N` (8-1024,
  default 128) sizes the game heap; running out stops with a clear error. Asset limits:
  docs-pending/asset-limits.md.
- `HWVX_TEX_BUDGET=MB` (default 512): GPU texture memory kept before the least recently used go.
- `hwvx-audiodec IN OUT.wav|- [--mono] [--rate HZ]` (built with the game) decodes WAV, FLAC,
  Ogg Vorbis and MP3 for tools/xdl_media.py and tools/xdl_mod.py (`HWVX_AUDIODEC` names it);
  a mod's `"sounds"` are decoded by the game itself. `tools/mod_sound_test.sh` hears one in a race.
- `HWVX_LAUNCHER_SHOT=file.bmp` saves the launcher's first frame and closes it
  (testing). `HWVX_LAUNCHER_TAB=play|games|saves|convert|mods|settings|credits` opens
  that page (`settings/display|audio|controls|game`: and that section); `HWVX_LAUNCHER_INPUT="rb,ddown,a"` presses keys (`pgup pgdn tab up
  down left right enter esc`), gamepad buttons (`lb rb a b start dup ddown dleft
  dright`), clicks (`click:X:Y` in the 640x420 view) and the wheel (`wheel:N`,
  notches, up positive) first, and the shot is
  taken after them; `HWVX_LAUNCHER_DISC=pc=IMAGE` (or `ps2=`) imports a disc
  image as if picked; `HWVX_LAUNCHER_IMPORT="FILE;FILE"` opens the saves
  preview. With `HWVX_PREF_DIR` none of it touches your own files.
- Making levels: the level editor in the data browser (`tools/browser`) has a user guide in the
  superproject, `docs/level-editor.md`.
- `HWVX_VIEWER=port` runs the game as the data browser's preview and editing
  server instead of the game (`src/port/viewer.c`; 0: any free port, logged):
  line-delimited JSON on 127.0.0.1 to list and load packs, read their nodes,
  get and set fields, frame them and save frames (`docs/viewer-protocol.md`).
  `HWVX_VIEWER_SCHEMAS=dir` names the schemas folder. Its window is hidden:
  the browser shows the picture in its own window, through shared memory
  (`frames`); `HWVX_VIEWER_WINDOW=1` shows the game's window as before
  (debugging; the browser's `--viewer-window`), `HWVX_VIEWER_STATS=1` logs the
  readback's cost each second. Packs load with their sounds (the browser's
  textures, sounds and songs, decoded and played by the game);
  `HWVX_VIEWER_AUDIO=0` loads them without. `world` loads a whole level as
  the game does, its quadrants streaming around the camera (orbit or free
  fly), with overlays (regions, loaded quadrants, collision, volumes, spawns,
  nav paths; `src/port/viewer_world.c`). The browser is
  `tools/browser` (`cargo run --release --manifest-path tools/browser/Cargo.toml
  -- --data DIR`), and `tools/viewer_client.py` sends requests from the shell.
- `HWVX_AUDIODUMP=file` writes the mixed audio to `file`, raw float32 stereo
  at 48000 Hz (e.g. `ffplay -f f32le -ar 48000 -ac 2 file`).
  A level's song starts only after the intro objectives box's Continue (every level song opens with a
  silent hold loop until the level script jumps it to its main section), so a run with no input has
  no music in its dump: press A first (e.g. `HWVX_AUTOINPUT="+240:a,+60:a"`).
  `xdlrs audio level DUMP.f32 [--window S] [--from S]` prints a dump's loudness per window and band.
- `HWVX_FPSLOG=1` logs the frame rate and the game's average frame delta every 5 s.
- `HWVX_GPUTIME=1` logs every 120 frames the EFB and window size, the render passes,
  clears, EFB copies (and their size), display copies and readbacks per frame, and the
  GPU time per frame: on OpenGL split by `GL_TIME_ELAPSED` queries into the scene,
  shadow volumes, the shadow mask's EFB copy, the draw applying it, the rest and the
  display copy (Apple's GL books the copy under the draw after it); on SDL_GPU the
  CPU's wait on the frame's fence (it adds a stall). `tools/gputime.sh` runs one
  unpaced timed run at a window size (`HWVX_START=race:mode=challenge
  HWVX_AUTOPILOT=1` for a race; the attract demo is split screen, so no shadows).
  What grows with the window is the shadow mask, not the scene (OpenGL, a race,
  M2 Max: the scene 0.7 ms at 1280x960, 1.0 at 3600x2160). The game counts its
  shadow volumes in the EFB alpha, copies the EFB (the game's only `GXCopyTex`)
  and darkens where the copy's alpha isn't 0 with one full-screen quad. The port
  counts the volumes in the stencil as well, copies nothing and draws the quad
  where the stencil isn't 0 (no full-EFB copy, and on SDL_GPU no render pass
  split for it; identical up to 63 overlapping volumes). The cost was the
  quad: its alpha compare only exists in the general shader (`gx.frag`), which
  over the whole EFB cost more than the copy, so with the stencil the compare is
  rewritten as an ADD giving the same value and the quad gets a specialised
  shader (on SDL_GPU precompiled as `gx_tev9`, its setup in `tools/tevkeys.txt`); OpenGL at 3600x2160
  went from 4.4 to 2.0 ms of GPU. `HWVX_SHADOW_COPY=1` keeps the EFB copy (to
  compare; also used by a renderer without stencil, logged as `shadow mask:`);
  OpenGL's copy keeps its texture storage instead of reallocating it each frame.
- `HWVX_FPSHUD=1` draws an on-screen overlay, top left: current FPS, the average
  since boot, and the 1% low; frame gaps over 250 ms (movies, loads) don't count.
- `--show-position` (or `HWVX_POSHUD=1`) draws under it, per human player, the car's
  position (x y z), heading in degrees (forward is sin h, 0, cos h: the `start` of a
  custom world's `world.jsonc`, `HWVX_LEVEL_START`), speed and the collision grid
  square it is in (`CELL x y z`), in any level. F9 writes the same to the log as one
  line per player (`pos: player 1 x ... heading ... cell ...`) to mark a spot while
  driving. `HWVX_DUMP_HUD=1` puts the readouts in `HWVX_DUMP` frames too (they are
  left out by default).
- `HWVX_THREADTRACE=1` logs every background world/car load: how long it held
  the giant lock, and how long the frame that started it waited for it. A load
  that never runs, or a wait of many milliseconds, means the loader thread is
  being starved; see `Port_GiantLock` in `src/port/os.c`.
- `HWVX_NO_DIALOG=1` skips the error dialog on a fatal error (scripted runs).
- `HWVX_NO_TEVGEN=1` draws everything with the general pixel shader
  (`gx.frag`) instead of the ones specialised to each TEV setup
  (`src/port/gx_tevgen.h`), to compare. `HWVX_STATS=1` logs how many draws
  used which.
- `HWVX_NO_MESHCACHE=1` builds pack geometry's vertices on every draw, as
  before the mesh cache (`src/port/gx_mesh.c`), which otherwise builds each
  level's vertex and index buffers the first time it is drawn and keeps them on
  the GPU until its pack is released. `HWVX_MESHVERIFY=1` checks every draw
  against a fresh build and logs what differs (geometry rewritten in place).
  `HWVX_MESHSHARED=1` stores each vertex once and draws with indices (less
  memory, but a few edge pixels differ on Apple GPUs; the default stores the
  triangles' vertices in order and matches the per-draw build exactly).
  `HWVX_STATS=1` logs the cache's draws and memory, the vertex bytes uploaded
  per frame and the CPU time spent drawing pack geometry.
- Textures (`src/port/gx_tex.c`): block-compressed ones go to the GPU as they
  are stored, where it samples BC1/BC3 and draws them the same: the PC
  release's DXT1/DXT5 when it is drawn with its own colours (`pctextures=pc`;
  with the GameCube's, the default, each texel is squared, so they are
  decoded), and GameCube CMPR re-tiled to BC1 only where every colour comes out
  as the GameCube draws it (few do: its middle colours are 5/8 of the way,
  BC1's 21/32, and its transparent texels keep a colour that the GO sign's glow
  shows). The rest decode to RGBA8 on the CPU at first draw, as the hardware
  would. `HWVX_TEX_CMPR=close` also takes CMPR textures whose transparent
  texels are safe (middle colours up to 12 levels off; a third of the memory).
  `HWVX_TEX_DECODE=1` decodes everything. Textures with the same content share
  one GPU texture (`HWVX_TEX_SHARE=0`: one per texture object). `HWVX_STATS=1`
  logs the textures resident, their memory against RGBA8 and the time first
  draws spend making them.
- `HWVX_TEVKEYS=tools/tevkeys.txt` appends each TEV setup the game uses that
  the file doesn't have yet. SDL_GPU only has specialised shaders for the
  setups listed there (rerun `xdlrs shaders gen`); OpenGL builds its own.
  `tools/tevcheck.sh tools/tevkeys.txt --random 2000 --exact` checks the
  specialised shaders against `gx.frag` (needs a display).

`xdlrs shaders gen` (`tools/xdlrs`, run in the checkout) regenerates
`src/port/gx_shaders.h` after a change in `src/port/shaders/` or
`tools/tevkeys.txt`: GLSL for OpenGL, and glslang → SPIR-V (Vulkan),
SPIRV-Cross → MSL (Metal) and HLSL → DXC → DXIL (Direct3D 12). The header is
committed, so building the game needs none of these tools. It looks for them
in `~/.local/opt/shadertools/{bin,dxc/bin}` (`--tools DIR`), then on `PATH`;
glslang and SPIRV-Cross build from the Khronos sources with CMake (Homebrew's
`glslang`, `spirv-cross` and `directx-shader-compiler` work too), and DXC
has prebuilt Linux releases (keep its `lib/` next to `bin/`: `libdxil.so`
signs the DXIL, which Direct3D 12 requires). A shader whose SPIR-V comes out
as the header has it keeps its committed SPIR-V, MSL and DXIL, so a rerun on
another machine (another dxc build gives other DXIL) only changes the shaders
whose source changed; `--fresh` rewrites them all.

`tools/xgc_inspect.py` (a data pack's TOC, header, root objects and which words are
pointers, for writing swap walkers in `src/game/Port_Swap.c`) was removed; git history
keeps it.

`hwvx-decomp asm-args NAME...` reports which argument registers a function reads
in the original, and which it passes straight on to a call; use it to settle
call sites that disagree with a definition.

`hwvx-decomp gen-protos` also declares functions whose signatures use a type local to
their own file, with those pointers as `void *`; the declaration is hidden from
that file and from files that declare the function with their own copy of the
type (CMake defines `HWVX_SRC_<file>` for each game source).

### Updating from the decomp

`hwvx-decomp import --merge` three-way merges the decomp's changes since
`src/game/DECOMP_REVISION` into the patched files (base: old decomp file,
ours: `src/game`, theirs: new decomp file). New code arrives unrewritten;
resolve any conflicts, then rerun steps 2–7 (all idempotent). Run `hwvx-decomp fieldify`
with `--only <merged files>` so files the merge didn't touch keep their hand
fixes (the import prints the command).

## Status

Work in progress: it plays the intro movies, boots to the title screen, the
menus work with gamepad or keyboard, and races (including the attract-mode
demo) run with graphics, sound and music.

- [x] Build system, platform layer: window/GL context, VI frame pacing,
      threads, heap arena + handles, DVD → data dir, CARD → save files,
      PAD → SDL gamepad/keyboard, AX mixer → SDL audio stream, MTX/VEC
- [x] Pointer slots, pointer↔integer conversions and struct pointer fields
      converted to 32-bit handles (tool-driven, ~9k sites)
- [x] Game sources compile and link on 64-bit (x86-64 Linux, GCC)
- [x] Decomp code merged in up to the latest decomp commit (see
      `src/game/DECOMP_REVISION`)
- [x] Globals from the original data sections (`src/game/data_gen.c`)
- [ ] Byte-swapping of asset formats on load (`src/game/Port_Swap.c`): pack
      container and tables, textures, SFX, shaders, the MCP, interfaces,
      worlds (cars, quads, items, lights) and cars are done; triggers/actions,
      animation key data and geometry are next
- [x] GX renderer: FIFO/display-list vertex decoding, all texture
      formats, matrices, texgen, lighting channels, TEV, blending, fog
      (no render-to-texture or indirect texturing yet), on OpenGL
- [x] SDL_GPU renderers: Vulkan (Linux, and MoltenVK on macOS) and Metal
      tested; Direct3D 12 tested under CrossOver only, not on Windows hardware
- [x] Music
- [x] THP movies; the PC's Bink and the PS2's PSS movies through the player's FFmpeg (`src/port/bink.c`, `pss.c`)
- [ ] Aux-bus reverb, ADPCM
- [ ] Logitech wheels / force feedback via SDL haptics (no wheel reported yet)
- [ ] IPL ROM font for the debug text printer (empty font for now)

### Missing game code

The decomp now has C for every game function; a few are still m2c-quality
drafts that need checking against the assembly when they misbehave.
