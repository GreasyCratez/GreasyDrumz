# GreasyDrumz — design notes

A fusion drum computer: the voice layout of a six-part analog drum synth, the step grid of a rhythm composer, and a multi-engine page for how each hit is built. The sound is original. No samples, no ROMs, no wavetables shipped in Content/.

The four reference photos are in `briefs/GreasyDrumz-ref/` (four-voice, six-voice, rhythm composer, multi-engine). They set the job, not the artwork. Nothing on the skin, in the program names, or in `plugin.json` names another maker.

## Signal

Each voice is snapshotted at the trigger (tune, decay, model, the bus does not rewrite a hit that is already ringing).

- Kick: a sine body with a pitch drop, a click, and a choice of Sub / House / Jungle / Boom.
- Snare: a body sine, a snap, and noise. Tight / Disco / Jungle / Brush.
- Clap: a short burst of delayed noise hits into a band-pass. Group / Room / Tight / Loose.
- Hats: six inharmonic partials plus noise, high-passed. Closed and open share the engine; the open one decays longer. Silver / Dark / Digital / Shaker. Choke kills the open hat when a closed hat is triggered on the same sample, and the pattern skips the open lane when both steps are lit and Choke is on.
- Tom: a pitched body with a bend. Tom / Rim / Conga / Block.
- Ride: partials plus a noise wash. Ride / Crash / Bell / Stack. The A# key shortens it into the bell.

Each part adds two original generators after its model, before velocity and voice level. The wave uses a sine-table carrier and modulator. FM shape increases both the non-integer ratio and the decaying modulation index. Wave pitch is relative to the tuned model. Grain crossfades band-limited noise with a phase-modulated metallic pair. Both layers have independent exponential decays and stay active until their own tails end. Hat choke also kills the open hat's added layers. See `src/drum_layers.h`.

The summed sources feed a per-voice 12 dB/octave state-variable filter and a dual-envelope transient shaper. The fast detector follows the absolute audio amplitude. The adjustable slow follower tracks it, and their normalized difference blends the attack and sustain gains. Each hat has its own filter and followers. Its settings are shared with the other hat. Dry defaults bypass both processors. The voice's stereo gain follows the part's level and pan controls throughout the tail.

The edit surface follows the side-by-side, per-voice synthesis workflow described in the [DrumComputer manual](https://downloads.sugar-bytes.de/manuals/DrumComputer.pdf). Digital percussion and transient controls draw on the [LXR-02](https://www.ericasynths.lv/drum-synthesizer-lxr-02-1132/). The kit overview draws on the hands-on mixing workflow of the [TR-1000](https://www.roland.com/us/products/tr-1000/). The algorithms, panel art and kits are original.

Bus, in order: punch (a high-pass of the hit added back), drive, compressor (Glue sets the release), room (four short combs, skipped when Room is near zero), tilt, then the bends, then the smoothed master level and a soft ceiling. The ceiling is after the level knob, so a hot Level cannot pass full scale.

Inactive voices do not run. Filter coefficients are set at the trigger. The sine is a wavetable. `std::exp` is not used per sample.

## Keys

Pitch class, every octave, so a Key 61 plays a kit on the white keys. C kick, D snare, E clap, F closed hat, G open hat, A tom, B ride. Black keys are the accents (click, sidestick, tight hat, high tom, bell). Not General MIDI.

## Pattern

Sixteen steps, seven lanes plus an accent row. The clock is the MPC transport: sixteenths from `ppqPos`, not a wall clock. Swing delays the odd steps (or rushes them, below 50). Human is lateness only, up to about 16 ms, from a hash of the step so it repeats. Flam is a second hit on the snare and the clap, 8–32 ms. Slip (BENT) jumps a step forward or back. There is no on-screen playhead; drawing one would need the audio thread to talk to the UI.

## Bends

Bend off forces Wobble, Crush, Ring, Slip, Dirt, Echo and Route to zero, and those branches are not entered, so the stock hit is bit-identical. Wobble wanders the kick pitch. Crush sample-holds and quantises. Ring multiplies the snare body. Dirt adds noise into the snare. Echo is an eighth-note slap. Route Cross adds a little of the hat into the kick's pitch. Route Feed adds the last bus sample into the room send.

## Identity

uid `Grmz`, slug `greasydrumz`, version 0.3.1 (PluginInfo version 301). Since 0.3.1 every part starts centred and the `<part>_pan` control is an absolute pan (it was a trim on a fixed stage layout). Indices 0–203 and the first fourteen program slots keep their 0.1.0 order. The six eight-parameter layer blocks occupy 204–251 in kick, snare, clap, hat, tom, ride order. The channel blocks occupy 252–293 with seven controls per part in the same part order. BENT is REV GC-80, copper mask, a raccoon at a drum in the pour.

## Tone3000

2026-12-13. A note-making drum synth is not a capture of someone else's circuit, and a capture cannot voice a hit this plugin has to synthesise itself. No capture was downloaded and none is shipped.

## Licence

The DSP is original and MIT. The skin fonts Barlow and Sedgwick Ave are SIL Open Font License (copies of the licence are in `tools/fonts/`).
