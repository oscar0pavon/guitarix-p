# guitarix-p

> **Unofficial fork** of [Guitarix](https://github.com/brummer10/guitarix), modified by Oscar Pavon since December 2026
> to add an amp-style window. It is not maintained or endorsed by the Guitarix authors,
> so please report problems with this fork here and not to them.
>
> **AI project:** the changes in this fork are written by AI (Claude, by Anthropic) under the direction of
> Oscar Pavon, who does not write the code. Review and test it before you rely on it.
> The original Guitarix code is the work of its own authors.

![Amp window of this fork](documentation/amp-window.png)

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

## Amp window (this fork)

This fork opens a 3D amp stack in place of the usual window, on the same audio engine. It is drawn with Vulkan and needs
a Wayland session.

- Seven amps: Crystal Clean, Vintage Blues, Classic Rock and Modern Metal on guitarix's tube models, NAM Capture,
  High Gain and Combo Rhythm. Choosing one sets its sound and starts from a clean one.
- High Gain is a new engine module (`highgain`) following the lead channel of a published high gain head schematic. It is
  an early version, has only been judged by measurement, and is not affiliated with or endorsed by any amp maker.
- Head, full rig and pedal views. Twelve built-in cabinets, with a choice of color, covering and cloth.
- Compressor, Boost, Overdrive, Distortion, Chorus, Tremolo, Delay and Reverb pedals. Build your own board by dragging them in the pedals view; it stands
  beside the rig. Drag the background of the rig view to look
  around it, double-click to return.
- **Rigs** save a whole sound under a name and replace presets.
- NAM Capture loads your own `.nam` file, and the amps that take one a cabinet impulse (`.wav`). None are included.
- Input, Gate and Output, level meters and Mute.
- Drag a knob up or down (Shift for fine adjustment), scroll over it, or double-click to reset it.

It is a work in progress, see [TODO.md](TODO.md). It needs Wayland and does not use GTK. The original
window, with its rack, tuner, MIDI learn, Live Play, session management (NSM) and remote engine, is gone. `--nogui`
still runs the engine alone.

Building needs [pengine](https://github.com/oscar0pavon/pengine), built beside this repository, with its pway and pfonts
libraries. To try it without installing, build and run from `trunk`:

    ./build/src/gx_head/guitarix -B src/gx_head/builder

The models are exported with Blender by `trunk/tools/export_studio_models.py`.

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
- libjack-dev | libjack-jackd2-dev,
- liblilv-dev,
- liblrdf0-dev,
- libsndfile1-dev,
- libfftw3-dev,
- lv2-dev,
- python3,

## Hardware Optimization and Containerized Deployment

Guitarix can be easily built with hardware optimizations and deployed in a containerized environment using GuitarixContainer, a Docker-based solution. This approach ensures the code is automatically built for your hardware, enabling low-latency performance, especially when running Neural Amp Modeler (NAM) module. Perfect for devices like Raspberry Pi or laptop/workstation setups. Learn more at the [GuitarixContainer](https://github.com/fjammes/GuitarixContainer) GitHub repository.

