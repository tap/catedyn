<!-- Copyright 2026 Timothy Place -->

# Moving a band and a crossover

[A multiband compressor](multiband.md) set a band's threshold from a control thread.
Two changes a host makes are not so plain: bypassing a band and bringing it back, and
moving a crossover. Each, done in one design, is loud. This page measures how loud, and
has the lines that are not.

Every number is the notebook's or a requirement's, in `float` at 48 kHz, order 4, the
bands 4:1 above -24 dB with an attack of 480 frames, unless its sentence says otherwise.

## A band muted

A mute is the one that is plain. A `gain` after each band's compressor is the band's
level, and 0 mutes it over the gain's own ramp:

```cpp
{{#include ../../examples/multiband.h:mute}}
```

`set_band()` looks into a band that is a chain and sets the one stage whose design the
type names, and `reductions()` reads the one stage that has a reading, so a muted band's
compressor is still metered:

```cpp
{{#include ../../examples/multiband.cpp:use_mute}}
```

## A band back from its bypass

### What you would naturally write

A bypass has no switch: it is a design, a ratio of 1 and no make-up. So you would keep
two designs for the band, the one that works and the one that passes, and set whichever
the button asks for.

### What it costs on the target

Going in, the reduction leaves at the times of the design that was set. With the band's
own times, a release of 4,800 frames, a band that read 13 dB reads 13.04 dB 384 frames
later. The battery measures it:

```sh
build/tests/catedyn_tests_multiband --gtest_filter='*ABypassLeavesOverItsOwnShortTimes*'
```

Coming back is worse. The make-up returns with the design, at once, and the reduction
returns over the attack. Between the two the band is louder than either of its states: a
tone at 1 kHz and -6 dBFS passes the louder state by 5.6 dB with 6 dB of make-up and by
11.3 dB with 12 (CDY-MULTIBAND-025).

### What catedyn does instead

The bypass's design shortens both times, so that what reduction there was leaves over
them, and the way back is a run of designs, the make-up spread evenly in decibels over
five attacks:

```cpp
{{#include ../../examples/multiband.h:bypass}}
```

With those short times the same test's band reads 0.04 dB after 384 frames. What the
band comes back to is the host's to keep:

```cpp
{{#include ../../examples/multiband.cpp:into_bypass}}
```

Coming back, a design goes ahead of each callback. Each is made and set on the control
thread, in its own chain, and posted whole, as on the page before:

```cpp
{{#include ../../examples/multiband.cpp:back}}
```

The example is one thread that plays both in turn. A host does not loop so: a mailbox
keeps the newest design alone, so its control thread posts the next step when it has
seen a callback pass.

At an attack of 480 frames and callbacks of 64 that is 39 designs. The band is then never
louder than the louder state by 0.1 dB. Its price is a dip meanwhile, 1.8 dB under the
quieter state with 6 dB of make-up and 5.0 dB with 12.

![The level of a tone in a band with 12 dB of make-up as the band returns from its bypass: set whole it is 11 dB louder at first; with the make-up spread over five attacks it dips 5 dB and is never louder than the louder state.](figures/multiband/bypass.svg)

To bypass the whole compressor, bypass every band. Passing the input in the chain's
place is a step wherever the bands' sum stands half a turn from the input.

## A crossover moved

### What you would naturally write

The alias's crossover steps: a design set between calls is the filter from the next
frame on. So you would make the crossover's design for the new frequencies and set it.

### What it costs on the target

Two things add under a signal. One is the filters' own break, a click. The other is the
compressors': the band a tone enters has not heard it, so the tone passes with less than
its reduction until that band has attacked.

The measurement moves the crossovers from 100 Hz and 1 kHz to 2 and 12 kHz under a tone
at 295 Hz and -6 dBFS, which goes from the middle band to the low one. In a step the
output passes the tone's settled level by 12.0 dB. A tone at 4,594 Hz, near the worst,
gives 13.3 dB, and the way back down 16 dB (CDY-MULTIBAND-022).

A ramp of 480 frames lowers the click by more than 25 dB and leaves the rest: 10.9 dB
over. A short ramp cures the filters and not the compressors.

From high up a step is loud whatever the compressors do. With every crossover of three
bands at 20 kHz, set to 5 to 50 Hz in a step, the sum reaches 24 full scales under the
worst input with the bands idle and 19 with them at work; over a ramp of 480 frames,
under 5 idle (CDY-MULTIBAND-024).

### What catedyn does instead

A host that moves a crossover writes the form that ramps, `catenae::redesign::ramps`,
the type's last argument. Each design then carries the length of its ramp, always
written, 0 for a jump.

```cpp
{{#include ../../examples/multiband.h:small_steps}}
```

The chain goes through a mailbox whole, as the bus does. The crossover's design is made
on the control thread and set there:

```cpp
{{#include ../../examples/multiband.cpp:moving_bus}}
```

What cures the compressors' part is time, in one of two ways. The first is small steps,
a design ahead of each callback, each ramped over the callback:

```cpp
{{#include ../../examples/multiband.cpp:far_steps}}
```

The second is one design whose ramp is the whole move:

```cpp
{{#include ../../examples/multiband.cpp:far_ramp}}
```

On the measurement's move the 150 small steps, 9,600 frames, leave 4.4 dB over the
settled level, and one ramp of 19,200 frames leaves 4.6 dB. Neither can do better than
about 4.5 dB: that is what a tone at a crossover has at rest, by the page before, and
the tone passes through a crossover on its way.

![The level of a tone at 295 Hz as the crossovers go from 100 Hz and 1 kHz to 2 and 12 kHz: 12 dB over its settled level in one step and 11 over a ramp of 480 frames; 4.4 and 4.6 dB in 150 small steps or over one ramp of 19,200 frames.](figures/multiband/moves.svg)

What that leaves a host to choose:

- A crossover that never moves, or moves only in silence, is the alias's default, which
  steps.
- A host that moves one writes `ramps`, with a length near the time between its
  designs.
- A far move is made of small ones, a design a buffer, over 9,600 frames at order 4 and
  19,200 at order 8. A mailbox keeps the newest design alone, so they are posted one a
  callback and not all at once.
- The simple way, up to 4.3 octaves, is one design whose ramp is 19,200 frames at order
  4 and 48,000 at order 8. Either way then stays within 0.8 dB of the 4.5
  (CDY-MULTIBAND-023).
- An attack under 480 frames takes as long as 480 does.

### What was given up

**Far moves stay loud.** Over 8.1 octaves the same small steps pass the settled level by
6.0 dB at order 4 and 6.5 at order 8, and one ramp of 19,200 frames at order 4 by 9.9 dB
up and 13.9 down (CDY-MULTIBAND-023). One ramp moves the corner fastest, in octaves,
where it is low.

**The dip is the price of the way back.** A make-up that ramped would bring a band back
in one design; the compressor has none.

**Nothing here is proven.** Each figure is a measurement of the tones and moves named,
and another tone can be louder.

The moves are measured again by
[the notebook](https://github.com/tap/catedyn/blob/main/notebooks/multiband.ipynb), on
the shipping code, and held by the requirements the sentences cite.
