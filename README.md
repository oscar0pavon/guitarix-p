# guitarix-p

> **Unofficial fork** of [Guitarix](https://github.com/brummer10/guitarix), modified by Oscar Pavon since December 2026
> to add an amp-style window. It is not maintained or endorsed by the Guitarix authors,
> so please report problems with this fork here and not to them.
>
> **AI project:** the changes in this fork are written by AI (Claude, by Anthropic) under the direction of
> Oscar Pavon, who does not write the code. Review and test it before you rely on it.
> The original Guitarix code is the work of its own authors.

![Studio window of this fork](documentation/studio-window.png)

Guitarix is a modular, virtual amplifier for Linux.
With Guitarix you can choose different preamp and amp models
and /or could load [*.nam files](https://tonehunt.org/all) with the [Neural Amp Modeler](https://github.com/sdatkinson/NeuralAmpModelerCore) modules,
or load [*.json or .aidax files](https://cloud.aida-x.cc/all) with the [RTNeural](https://github.com/jatinchowdhury18/RTNeural) modules, 
to simulate a specific hardware unit.
Combine them with various effects and speaker cabinet emulations
and/or load your own Impulse Response files
to come up with your very own tones.
Guitarix comes as a standalone application or as [vst3 plugin](https://github.com/brummer10/guitarix.vst).
Its modules are also available in the LV2 plugin format, 
which you can incorporate into your DAW of choice. 
Furthermore, it can even be run headless, so you can turn a Raspberry Pi, 
or any other such devices, into a dedicated amp modeler. 
You can even control Guitarix via a MIDI controller or foot-board.

Guitarix comes with an extensive list of effects 
including compression, distortion, modulation, reverb, delay, EQ, etc. 
Some of the effects modules that are included in Guitarix 
are influenced by some popular hardware units, 
for example the Tube Screamer is, not surprisingly, based off of the Ibanez Tube Screamer.
Guitarix can also load up LADSPA and LV2 plugins to comply the effect chain.

## Studio window (this fork)

This fork opens a new window styled like a real amp stack, on the same audio engine.

- Four amps built on guitarix's tube models, each with its own look and sound: Crystal Clean, Vintage Blues, Classic Rock
  and Modern Metal. Choosing one sets the tubes, tone stack, cabinet, noise gate and knobs.
- High Gain amp that distorts by itself, a new engine module (`highgain`) with Gain, Low, Mid, High, Post, Resonance and
  Presence, and a Tight or Thick voicing. It follows the lead channel of a published high gain head schematic: six tube stages, tone stack, recovery stage
  and a simplified power amp. It is an early version: it distorts less than a capture of the real amp, has only been judged by
  measurement, and reuses the Modern Metal artwork. It is not affiliated with or endorsed by any amp maker.
- Amp head with Gain, Drive, Bass, Middle, Treble, Presence and Master. The lamp switches the tone stack and presence on and off.
- Choosing an amp starts from a clean sound: rack effects off and cabinet tone reset. Cabinet models play at matching levels.
- Each amp has its own knob style and set of controls. Crystal Clean has a Bright switch.
- Pedal board with Overdrive and Distortion left of the amp. Each amp switches on its usual pedals, which provide most of the distortion.
- Guitarix's own tube models give little distortion at moderate settings, so Classic Rock and Modern Metal rely on the pedals. With them switched off these amps sound almost clean.
- NAM Capture amp that loads your own `.nam` file, with six colors and a switch to turn the cabinet off. It can also load a cabinet impulse (`.wav`) in place of the guitarix cabinet. No captures or impulses are included.
- Cabinet selector with the matching speaker layout, and a separate cabinet color.
- Top bar with Input, Gate, preset selector, Mute and Output, with input and output level meters.
- Choosing an amp switches off NAM, RTNeural and the mono convolver. The window shows them if a preset turns them on again.
- Drag a knob up or down (Shift for fine adjustment), scroll over it, or double-click to reset it.
- Click a knob's name to switch its module on or off.
- **Classic view** opens the original window with the rack and all other features.

It is a work in progress, see [TODO.md](TODO.md). Session management (NSM), Live Play and hide-on-quit startup options open the classic window.

To try it without installing, build as below and run from `trunk`:

    ./build/src/gx_head/guitarix -B src/gx_head/builder

The artwork is rendered with Blender by `trunk/tools/render_studio_art.py`.

## Documentation
[Standalone app](/documentation/standalone-app-overview.md)

[LV2 plugins](/documentation/lv2-plugins-overview.md)


## License and credits

Guitarix is the work of Hermann Meyer, James Warden, Andreas Degert, Pete Shorthose and the other
Guitarix contributors. The changes in this fork are Copyright (C) 2026 Oscar Pavon.

The code written for Guitarix, including these changes, is licensed under the GPL version 2 or later.
Some bundled parts are GPL or LGPL version 3 or later, so Guitarix as a whole is distributed under
the GPL version 3 or later. See [trunk/COPYING](trunk/COPYING).

## Building guitarix from source code

- git clone https://github.com/oscar0pavon/guitarix-p.git
- cd guitarix-p
- git submodule update --init --recursive
- build [pengine](https://github.com/oscar0pavon/pengine) in `../pengine` (it needs [pway](https://github.com/oscar0pavon/pway) and [pfonts](https://github.com/oscar0pavon/pfonts) installed)
- cd trunk
- ./waf configure --prefix=/usr  --includeresampler --includeconvolver --optimization 
- ./waf build
- sudo ./waf install

## (build) Dependencies

- gperf,
- intltool,
- libavahi-gobject-dev,
- libbluetooth-dev 
- libboost-dev,
- libboost-iostreams-dev,
- libboost-thread-dev,
- libeigen3-dev,
- libgtk-3-dev,
- libgtkmm-3.0-dev,
- libjack-dev | libjack-jackd2-dev,
- liblilv-dev,
- liblrdf0-dev,
- libsndfile1-dev,
- libfftw3-dev,
- lv2-dev,
- python3,
- sassc,

## Hardware Optimization and Containerized Deployment

Guitarix can be easily built with hardware optimizations and deployed in a containerized environment using GuitarixContainer, a Docker-based solution. This approach ensures the code is automatically built for your hardware, enabling low-latency performance, especially when running Neural Amp Modeler (NAM) module. Perfect for devices like Raspberry Pi or laptop/workstation setups. Learn more at the [GuitarixContainer](https://github.com/fjammes/GuitarixContainer) GitHub repository.

