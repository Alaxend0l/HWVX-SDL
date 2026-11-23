# The Glitch That Launches Your Car Into Orbit — Explained Like You've Never Seen Code

(Companion to `atom-blaster-oob-jam.md`, written for humans, not engineers.)

---

## The setup

Picture a racing game where, if you drive your car into the narrow gap
between a wall and a fence while shooting your weapon, the car freezes...
sparks pile up into a solid glowing brick... and then, a few seconds later,
the car launches at 100× the speed of sound and sails clean over the level's
fences. This glitch ships in the original 2001 game — and every version
since, including this PC port.

We pointed scientific instruments at the game while it glitched, and this is
what it found.

## How a game "un-pauses" the laws of physics

A game never actually moves a car smoothly. Every frame, it asks:
"if my car moves for one forty-third of a second, where does it end up?"
But if something in the way gets hit halfway through, it can't just move the
car — it has to stop time at the moment of impact, bounce the car, then
resume time for what's left. And if the bounce creates another collision a
tiny bit later? Stop time again. Bounce. Resume.

This works beautifully — until it doesn't.

## The mistake: getting wedged

Now wedge the car between a wall and a fence, so both touch it at once.
The game's fix is "push the car out of the wall." That move shoves a corner
of the car deeper into the fence. So it fixes the fence — and pokes the wall
again. Wall. Fence. Wall. Fence. Each fix creates a new problem just *moments*
away, so the game keeps slicing time thinner and thinner to catch each
collision... and the slices get absurdly tiny — seventy *nanoseconds* long.
The frame is stuck: the game will never finish processing this one instant,
so after 102 attempts it gives up and moves on. Meanwhile, real time has
stopped for your car. That's the freeze you see on screen.

## The real mistake: the game is reading its own ruler's jitter

Here's where it gets beautiful. To decide how hard to bounce the car, the
game measures how far a corner of the car *moved between two checks* and
divides by the time between them. Speed equals distance divided by time —
totally sensible.

But the car's position is stored with limited precision, like a ruler that
can only read the nearest millimeter. The corner isn't actually moving
anymore — but a ruler that coarse can never show a *perfect* zero. It jitters
by one millimeter at minimum, forever, because that's the smallest mark the
ruler has.

So the game measures: the corner "moved" one smallest-possible unit.
Over seventy nanoseconds. Divide one unit by seventy nanoseconds and you get
a speed of **about three and a half thousand** — a completely fictional
speed, made of nothing but the ruler's own jitter. The game fully believes
it. And if you're wondering why this glitch gets *worse* at lower frame
rates: each attempt gets bigger the longer the frame was, and one of the
"ruler marks" divided by a too-small time only exaggerates. Same bug,
bigger numbers.

## The bounce that kicks harder than it should

Convinced the car is hurtling into the wall at 3,500 units per second, the
game does the responsible thing: it applies a bounce strong enough to undo
that speed. But the bounce's *direction* comes from the same jittery
measurement — and when the jitter happens to point the other way, the
"bounce" shoves the car *into* the wall instead of out of it. Same fiction,
opposite kick. Every correction adds a little speed, instead of removing it.
We measured these kicks reaching 190,000 times too strong. The car's
velocity doesn't just drift — it *ratchets*: punch, partial rebound, punch
harder, higher rebound... one measurement caught the car's internal speed
multiply by 65× in a single instant.

The weapon matters because each shot adds its own shoves and sparks,
shoving the car deeper into the pinch and giving the frozen frame more
chances to punch.

## Why the sparks pile up

Every punch tells the game to play a spark effect at the car's corner. The
game has a budget for visible sparks — about 500 on screen at once. The
frozen frame punches over a hundred times *per frame*, instantly spending
the entire budget, so the sparks overlap into that solid brick of light
you're seeing in the screenshot. The budget refills every frame. The punches
never stop.

## The launch

Remember: the game gave up after its 102nd attempt and said "fine, just move
the car the rest of the way." It still believes the car is traveling at tens
of thousands of units per second — its own fabricated speed — so the car
travels *that far* in one instant. It clears the fence, the level geometry,
sometimes the whole map. That's the launch. What you experienced as "the car
suddenly flew" is the game cashing out a speed it invented for itself.

## Could it be fixed?

Yes — and the fix is almost embarrassingly simple: don't compute the car's
bounce from a ruler measurement that's smaller than the ruler itself. The
game already contains a smarter formula for exactly this situation, used
everywhere else; this one corner code path just never got it. Other safety
nets would cap how many bounces one frame can apply, and stop the "stuck"
sticky-note the game leaves on the car that blinds its own recovery logic.

But there's an honest wrinkle: the 2001 original shipped this behavior. Fix
it and you're "fixing" the original game too. Which, admittedly, a lot of
players would call a feature.
