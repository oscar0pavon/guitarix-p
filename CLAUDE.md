# Guitarix, personal fork

The goal is a realistic amp-style GUI on top of the unchanged guitarix audio engine.
Open work is listed in [TODO.md](TODO.md).

## Build and run

All commands run from `trunk/`.

```sh
./waf build -j32
./build/src/gx_head/guitarix -B src/gx_head/builder
```

`-B` loads the glade files and artwork from the source tree. `/usr/bin/guitarix` is the installed build and does not include local changes.

## Studio window

| File | Content |
|---|---|
| `src/gx_head/gui/gx_studio_window.cpp` | Window, top bar, presets, style sheet |
| `src/gx_head/gui/gx_knob_panel.cpp` | Canvas widgets: amp stack and top bar knobs |
| `src/gx_head/gui/gx_pedal_board.cpp` | Pedals: their knobs and footswitches |
| `src/gx_head/gui/gx_amp_design.cpp` | The selectable amps: sound settings and label colors |
| `src/gx_head/gui/gx_level_meter.cpp` | Input and output meters |
| `src/gx_head/gui/gx_knob.cpp` | Knob drawing, dragging, parameter binding |
| `tools/render_studio_art.py` | Blender script that renders the artwork |

- `gx_main_window.cpp` opens the studio window. The classic window stays reachable from it.
- A knob is bound to an engine parameter by its string ID (`KnobSpec`).
- The Gain and Output knobs use `ui.studio_gain` and `ui.studio_output`. The amp design maps them to engine parameters.
- Knob and lamp positions in `gx_knob_panel.cpp` must match the coordinates in the render script.
- The NAM amp (`capture` in `AmpDesign`) uses `nam_colors` instead of the cabinet colors and maps Gain to `nam.input`.
- A new amp needs an entry in `amp_designs`, a style with the same key in the render script, a cabinet color and higher upper limits for `ui.studio_amp` and `ui.studio_cabinet_color` in `machine.cpp`.
- New source files and artwork are listed in `src/gx_head/wscript`.

Render the artwork after editing the script:

```sh
blender -b -P tools/render_studio_art.py -- src/gx_head/builder
```

## Distortion

The tube models (`tube.select`) give little distortion at moderate settings. Heavy distortion comes from the pedals.

THD of a 220 Hz sine, input amplitude 0.03 / 0.1 / 0.4, measured with the output turned down so nothing clips after the amp:

| Setup | THD % |
|---|---|
| `pre 12ax7/ master 6V6`, Pregain 16, Drive 0.9, no pedal | 0.0 / 0.0 / 0.1 |
| `6V6`, Pregain, Drive and Master at maximum | 29 / 42 / 46 |
| `12ax7`, same maximums | 0.3 / 30 / 44 |
| `pre 12ax7/ push-pull 6V6`, same maximums | 0.4 / 1.4 / 5 |
| Tube Screamer (`ts9sim`), drive 0.5 | 11 / 18 / 16 |
| Multi Band Distortion (`gx_distortion`), drive 0.7 | 4 / 29 / 44 |

Lower the output (`cabinettrim.level`) before measuring distortion: output clipping looks like amp distortion.

## Testing the GUI

Do not touch the user's running guitarix, sound setup or `~/.config/guitarix`.
Use `Xvfb`, a private dummy server (`jackd -n NAME -d dummy` with `JACK_DEFAULT_SERVER=NAME`) and a temporary `HOME` that contains an empty `.config` directory.

## Conventions

- Clean code over comments.
- `src/gx_head/engine/jsonrpc_methods-generated.cc` changes with the local gperf version. Do not commit that.
- Push with `/scripts/push`.
