<!-- Copyright 2026 Timothy Place -->

# Moving a band and a crossover

[A multiband compressor](multiband.md) made the chain. This page changes it while it
plays: a band's design set from a control thread and its reduction read, a band brought
back from its bypass, and a crossover moved. The last two, done in one step, are loud.
This page measures how loud, and shows the code that is not.

Every number is the notebook's, a requirement's or a named test's, in `float` at 48 kHz,
order 4, the bands 4:1 above -24 dB with an attack of 480 frames, in buffers of 64
frames, unless its sentence says otherwise.

## A knob turned

### What you would naturally write

A knob's message gives a band a new threshold. You would make the band's design where
the message arrives and set it in the chain that is playing.

### What it costs on the target

A designer in the callback is part of its deadline: one compressor's `from_spec()` is up
to 11,231 instructions on the M33 (`callmax_design_compressor`), and a whole chain's as
much as a callback of five bands. And a chain set on one thread while another runs it is
a race.

### What catedyn does instead

The audio thread takes the newest chain from a
[mailbox](https://tap.github.io/catenae/threads_and_clocks.html) ahead of a buffer, runs
its own copy, and posts each band's reduction back. It resets its memory once, before
the first callback, by `s_bus.reset(s_memory.state)`:

```cpp
{{#include ../../examples/multiband.cpp:audio_thread}}
```

The control thread keeps its bands' spec, `s_spec`, and a chain of its own, `s_desk`.
The example's `set_band(knob, spec)` makes a band's design, sets it in that chain by
the library's `catedyn::set_band(chain, band, design)`, and posts the chain whole. A
mailbox keeps the newest value alone, so two bands' designs posted before the audio
thread takes one would lose the first. A spec the designer refuses changes neither the
kept spec nor the chain, and posts nothing:

```cpp
{{#include ../../examples/multiband.cpp:control_thread}}
```

`reductions()` reads every band's reduction in dB, the lowest band first, positive for a
cut, the make-up left out. It is read
between calls on the chain's own thread and is the last frame's, so a reduction shorter
than a buffer can pass unread.

The figure is the bus under a generated bar: a drum at 55 Hz, a chord that swells, and
bursts of noise above 6 kHz. Each band answers its own part, by 3.39, 2.10 and 2.75 dB
at most; the middle's small rise where the chord is silent is the drum's start, heard
across the crossover.

![Each band's reduction over four seconds: the low band's follows the drum, the middle's the chord and the high band's the noise.](figures/multiband/reductions.svg)

A mute is a composition: a `gain` after each band's compressor
is the band's level, and 0 mutes it over the gain's own ramp.

```cpp
{{#include ../../examples/multiband.h:mute}}
```

The library's `set_band()` looks into a band that is a chain and sets the one stage
whose design the type names, and `reductions()` reads the one stage that has a reading,
so a muted band's compressor is still metered:

```cpp
{{#include ../../examples/multiband.cpp:use_mute}}
```

Two multibands joined with `|` are one chain of six stages. `reductions()` then has two
holders of bands to choose from, and is told which by its place:

```cpp
{{#include ../../examples/multiband.cpp:use_two}}
{{#include ../../examples/multiband.cpp:read_two}}
```

Under a name each is a chain of its own, and the short form reads it:

```cpp
{{#include ../../examples/multiband.cpp:use_named}}
{{#include ../../examples/multiband.cpp:read_named}}
```

## A band back from its bypass

### What you would naturally write

A bypass has no switch: it is a design, a ratio of 1 and no make-up. So you would keep
two designs for the band, the one that works and the one that passes, and set whichever
the button asks for.

### What it costs on the target

Going in, the make-up goes at once, so a band with some drops by it until the reduction
has left, and the reduction leaves at the times of the design that was set. With the
band's own times, a release of 4,800 frames, a band that read over 13 dB still reads
13.04 dB 384 frames later. The battery measures it:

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

With those short times the same test's band reads 0.04 dB after 384 frames. Going in is
one call of the example's `set_band(knob, spec)`, and what the band comes back to is the
host's to keep:

```cpp
{{#include ../../examples/multiband.cpp:into_bypass}}
```

Coming back, a design goes ahead of each callback:

```cpp
{{#include ../../examples/multiband.cpp:back}}
```

At an attack of 480 frames that is 39 designs. The band then passes the louder of its
two states by less than 0.1 dB. Its price is a dip meanwhile, 1.8 dB under the quieter
state with 6 dB of make-up and 5.0 dB with 12.

![The level of a tone in a band with 12 dB of make-up as the band returns from its bypass: set whole it is 11 dB louder at first; with the make-up spread over five attacks it dips 5 dB under the quieter state and is never louder than the louder one.](figures/multiband/bypass.svg)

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
gives 13.3 dB, and on the way back down another tone, 5,896 Hz, gives 16 dB
(CDY-MULTIBAND-022).

A ramp of 480 frames lowers the click by more than 25 dB and leaves the rest: 10.9 dB
over.

From high up a step is loud whatever the compressors do. With both crossovers of three
bands at 20 kHz, set to between 5 and 50 Hz in a step, the sum reaches 24 full scales under the
worst input with the bands idle and 19 with them at work; over a ramp of 480 frames,
under 5 idle (CDY-MULTIBAND-024).

### What catedyn does instead

A host that moves a crossover writes the form that ramps, `catenae::redesign::ramps`,
the type's last argument. Each design then carries the length of its ramp, always
written, 0 for a jump.

```cpp
{{#include ../../examples/multiband.h:small_steps}}
```

The chain goes through a mailbox whole, as the bus does, its memory reset once before
the first callback. The crossover's design is made on the control thread and set there:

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
- A host that moves one writes `ramps`, with a length near the time between its designs,
  and at least 480 frames where one design goes far from above 10 kHz.
- A far move is made of small ones, a design a buffer, over twenty attacks or more at
  order 4 and forty at order 8: 9,600 and 19,200 frames at an attack of 480. Each step is
  a twelfth of an octave or less, so a longer buffer takes a longer move.
- The simple way, up to 4.3 octaves, is one design whose ramp is forty attacks at order
  4 and a hundred at order 8, 19,200 and 48,000 frames. Either way then stays within 0.8
  dB of the 4.5 (CDY-MULTIBAND-023).
- An attack shorter than 480 frames counts as 480. A longer one was not measured; by
  the rule the mix preset's 960 frames double each length.

### What was given up

**Further moves take longer.** Past 4.3 octaves the small steps are the way and the one
ramp is not. Over 8.1 octaves the same small steps pass the settled level by 6.0 dB at
order 4 and 6.5 at order 8, and over twice the frames by 5.1 and 5.4; one ramp of 19,200
frames at order 4 passes it by 9.9 dB up and 13.9 down (CDY-MULTIBAND-023). One ramp
moves the corner fastest, in octaves, where it is low.

**The dip is the price of the way back.** The compressor's make-up does not ramp.

**Nothing here is proven.** Each figure is a measurement of the tones and moves named,
and another tone can be louder.

The figures' programme, moves and way back are measured again by
[the notebook](https://github.com/tap/catedyn/blob/main/notebooks/multiband.ipynb), on
the shipping code; requirements and tests hold the rest.
