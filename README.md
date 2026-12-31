# GreasyDrumz

![GreasyDrumz](docs/screenshots/greasydrumz.png)

GreasyDrumz 0.4.1 is a six-part drum synthesizer for Akai MPC standalone. Each part combines a drum model, an FM oscillator and a noise-to-metal texture generator. Six voice editors, a kit mixer and a clocked pattern share one stereo bus.

To hear the new engines, select **Glass Current** and start the MPC transport. Open **TOM** and turn **Wave mix** up to hear the pitched layer. Move **FM shape** from a round tone into a struck, metallic sound. On **SNARE**, turn **Grain mix** up and move **Alloy** from filtered noise toward ringing metal. Turn **Run** off on GRID to play individual hits from pads or keys.

It is an instrument. It does not run on the MPC Sample.

## Play it

White keys, every octave:

| Key | Voice |
|---|---|
| C | Kick |
| D | Snare |
| E | Clap |
| F | Closed hat |
| G | Open hat |
| A | Tom |
| B | Ride |

Black keys are the harder variants of the same voice: C# a clickier kick, D# a sidestick, F# a shorter hat, G# a higher tom, A# a bell. This is not a General MIDI map. A pad layout that expects clap on 39 or closed hat on 42 will not match; use the keys above, or the pattern.

Press play on the MPC and the pattern runs with the song. Swing, length (4–16 steps) and the accent row are on the GRID page. Run turns the pattern off without clearing it. Choke (MIX) stops the open hat when a closed hat lands on the same step.

## Pages

**PADS** (second page of MIX) remaps the pads: tap a sound, then hit a pad, and the two swap. **Reset All** restores the layout above. The map is saved with the project and in `pads.dat`; it changes incoming MIDI only, not the pattern.

The KICK, SNARE, CLAP, HAT, TOM and RIDE pages each edit one part. The first four columns are vertical Q-Link banks, read from top to bottom.

| Column | Controls |
|---|---|
| Drum body | Tune the entire hit and set the model's decay and tone. Pan places the part left or right. Every part starts in the centre, as on most drum machines; Width scales all the pans together (0 = mono). |
| Exciter | Three sound-specific controls and four model choices. Kick has Snap, Drop and Click. Snare has Snap, Body and Noise. |
| Wave / FM | FM shape moves from sine to a velocity-sensitive metallic attack. Pitch offsets the oscillator by up to two octaves either way. Decay sets its own tail, and Wave mix brings it into the hit. |
| Grain | Alloy blends filtered noise with inharmonic metal. Colour shifts the noise band and metal frequencies. Decay and Grain mix set the length and weight of the texture. |

The two Mix knobs share a blend. At zero, the drum model plays alone. Raising either mix brings its layer forward and reduces the model. When the two mixes total 100% or more, only the two new layers play, in proportion to their settings. Generator edits take effect on the next hit. The two hats share controls, with shorter layer tails on the closed hat.

The **FILTER** section processes the whole voice after its three sources are combined. Choose LP for low-pass, BP for band-pass or HP for high-pass. Cutoff spans 35 Hz to 18 kHz and Resonance emphasizes the band around the cutoff. The initial mode is Off.

**TRANSIENT** adjusts the attack and sustain independently by up to 12 dB in either direction. Window sets the response time of the slower envelope follower from 4 to 90 ms. A longer window keeps more of a rising hit under the attack control. Filter and shaper settings are read at each hit. For a shorter snare, try Attack at +3 dB, Sustain at −5 dB and Window around 20 ms.

Drag the far-right **LEVEL** fader to adjust the selected drum while it rings. It shares a parameter with that drum's KIT fader. Level and pan moves are smoothed over about 5 ms. The filter, shaper and fader are touch controls on the instrument pages. The existing program-mode Q-Link map and KIT faders are also available.

**KIT** puts all six voice levels and pitches together with master level, drive, compression and room. **MIX** holds the stereo bus, feel and output controls. **MIXER**, the tab after MIX, is a one-page mixer: a Pan knob over a Level fader for every drum, plus the master Width and Level. Its Q-Link columns read pan, level, pan, level (Kick + Snare, Clap + Hat, Tom + Ride, Master). **GRID** holds the 16-step lanes and transport macros. **BENT** opens the copper circuit board for Wobble, Crush, Ring, Slip, Dirt, Echo and Route, gated by Bend.

The master level is parameter 0. Route acts while Bend is on. Cross couples the hats to the kick pitch. Feed returns part of the bus to the room input.

## Programs

Glass Current emphasizes pitched FM toms and a long metallic ride. Dust Relay pairs a soft low end with filtered snare and clap noise. Tin Voltage uses short, inharmonic wave and metal layers.

The original fourteen slots are Crate, Warehouse, Liquid, Roller, Boom Bap, Trap Door, Garage, Peak Time, Rim Shop, Silver, Bent: Slip, Bent: Ring Dirt, Bent: Crate Echo and Bent: Crossfeed. These start with both new layer mixes at zero. Existing projects keep their parameter IDs and indices. Their tuning and clap tails can sound different because 0.2.0 corrects the original tuning and envelope behavior.

## Install

Copy the folder `GreasyCratez - VST - GreasyDrumz` into a `VST2 Plugins` folder on a drive the MPC can see.

The MPC must run **MPC OS 3.10.1 or later**. Turn on external plugins: **Preferences → Enhancements (Beta) → Enable Enhancements and External Plugin Support**.

## Verification and scope

Both MPC ARM builds passed the SDK validator. Offline checks covered voice isolation, all three filter modes, transient attack and tail gain, level changes during ringing hits, all 17 programs and preset reporting. A fresh native instance restored all 252 values from a 0.2.0 state chunk. All ten Windows editor pages rendered. Automated drags and filter-mode taps exercised every drum editor. Versions 0.3.1 (MPC OS 3.10.1.12, 2026-12-14) and 0.3.2 (MPC OS 3.11.0.12, 2026-12-17) were tested on an MPC Key 61. 0.3.3 only added the Sounds mode tile and Track Edit icon to 0.3.2. Version 0.4.0 (MPC OS 3.11.0.12, 2026-12-28) was tested on an MPC Key 61.

The sequencer follows the host transport and produces audio through the stereo output. It has no MIDI output, sample importer, per-voice audio outputs or on-screen playhead.

## Changes

- 0.4.1: factory preset volumes evened out, so this plugin matches the other GreasyCratez instruments. Saved projects keep their volume. Tested on the MPC Key 61 (MPC OS 3.11.0.12).
- 0.4.0: PADS page to remap pads.
- 0.3.3: Sounds mode tile and Track Edit icon added. Sound, parameters and Q-Links unchanged.
- 0.3.1: centred default pans, MIXER tab (pan and level for every drum, master width and level).
- 0.3.2: Kick Click and Kick Drop now reach zero, so Click 0 + Snap 0 gives a kick with no pop. Factory kits sound the same; saved settings near 0 are softer than before.
- 0.3.0 and earlier: six-part engine, 17 kits, filter and transient shaper, 16-step sequencer.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).
