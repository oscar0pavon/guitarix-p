# Guitarix, personal fork

The goal is a realistic amp-style GUI on top of the guitarix audio engine. The existing engine modules stay unchanged; the fork adds its own.
Open work is listed in [TODO.md](TODO.md).

## Build and run

All commands run from `trunk/`.

```sh
./waf build -j32
./build/src/gx_head/guitarix -B src/gx_head/builder
```

`-B` loads the glade files and artwork from the source tree. `/usr/bin/guitarix` is the installed build and does not include local changes.

## Pengine window

The new main window, drawn with pengine, pway and pfonts, in the same program. It replaces the studio window when it can. So far it shows the head of the selected amp in 3D with its knobs, and head and cabinet selectors under it: `guitarix --pengine` opens it beside the studio window.

- C code in `src/gx_window`, built as a library. `gx_window.h` is its whole interface; C++ never includes pengine headers.
- `gx_amp_scene.c` draws the amp. It looks through right handed matrices of its own, because the models are Z up and face -Y.
- `tools/export_studio_models.py` writes the `studio3d_*` files in `src/gx_head/builder` (heads, knobs, a layout per amp, light panorama) from the shapes in `render_studio_art.py`. Materials are flat: nothing is baked yet. Run `blender -b -P tools/export_studio_models.py -- src/gx_head/builder`.
- Knob names are drawn with pfonts (`pengine/text.h`) over the models; there are two fonts, one for the flat controls that follows the window and one for the names on the head that follows its size, loaded again when either changes. The scale dots are geometry printed on the faceplate by the export script. `studio3d_label.ttf` links to the repository's Roboto Condensed Bold.
- pengine ignores glTF node transforms, so the export bakes them into the vertices.
- `gx_amp_selector.c` draws the flat icons with pfonts rectangles. Its `cabs` table and `GX_CAB_COUNT` follow `cabinet_models`. Its `amps` table, `AMPS` in the export script and `GX_AMP_COUNT` follow `amp_designs`; the knobs of each head follow `head_controls` in `gx_knob_panel.cpp`.
- A gig is a preset in the bank `Gigs` (`gx_gigs.cpp`). Presets skip `ui.studio_gain` and `ui.studio_output`, so a gig keeps them in `ui.gig_gain` and `ui.gig_output`; only `Gigs::load` reads those. `gx_gig_bar.c` draws the controls and takes typed text through `pe_input_text`.
- `gx_top_bar.c` draws the flat Input, Gate and Output knobs, meters and Mute. Its knobs are ordinary `GxKnobName` entries. Meters do not count in `changes`, so they alone keep the idle frame rate.
- Custom choices go in the floating Amp and Cab panels (`gx_options.c`), not on the gig view. The host sends them as `GxOption`s, from `PengineWindow::show_options`.
- The lamp and Bright are clicked on the faceplate (`gx_faceplate.c`); the logic is `toggle_power` and `toggle_bright` in `gx_amp_design.cpp`.
- A cabinet is two models: `studio3d_cab_<shape>` and `studio3d_cover_<shape>_<color>` (covering and piping). `ui.gig_cab_color` picks the color, 0 for its own. `CAB_COLORS` in the export script follows `cab_color_names`.
- A model of a single material has no parts in pengine and `load_model` rejects it; the window then draws nothing and says which file on stderr.
- `gx_file_list.c` is the file browser. The window only shows names; the host lists the folder and loads what `pick` names. NAM loads on a timer, so `check_capture` looks at `nam.loadfile` later.
- `gx_window_show_cab(GX_CAB_COUNT)` means an impulse is the cabinet: a 4x12 with no icon selected.
- The pedals are loaded as amps are (`studio3d_pedal_<key>.layout`), drawn in the gig view. `PEDALS` in the export script and `pedal_kinds` in `gx_amp_scene.c` follow `gx_pedal_board.cpp`; footswitch and lamp are offsets from the first knob, and a footswitch toggles that knob's module.
- Two views, `GxView`: the head alone and the gig. Each has a row in `framings` (`gx_amp_scene.c`); the cabinet row only exists in the gig view.
- The window draws at 30 frames a second and drops to 10 when nothing changes; full rate took most of the GPU. Anything new the host shows must count in `changes`.
- To measure the GPU load of the window alone, read `drm-engine-gfx` in `/proc/PID/fdinfo`.
- Cabinets are `CABINETS` in the export script; the `cabs` table in `gx_amp_selector.c` gives each cabinet model its shape.
- Ambient occlusion is pengine's (`pe_shadow_map_occlude`): a second map holds the depth the camera sees. `OCCLUSION_RADIUS` in `gx_amp_scene.c` sets its reach, 0 turns it off.
- The models fill much of `ENGINE_MEMORY`; when it runs out pengine prints `Array growth failed` and hangs.
- It runs on its own thread. `PengineWindow` (`src/gx_head/gui/gx_pengine_window.cpp`) is the only code that touches the engine, on the GTK main loop: the window asks through `GxWindowHost` and a `Glib::Dispatcher`. It closes the window on `GxExit::signal_exit`, because guitarix quits with `_exit()`.
- A working knob needs a `GxKnobName`, its name in `knob_names` (as in the layout file) and a parameter in `bindings`. The bindings are those of the full head in `gx_knob_panel.cpp`; Gain is also followed by `apply_gain`. A switched off knob is lit by `dim_lights` and its name faded.
- The guitarix JSON-RPC `set` (`-p PORT`) takes switches as `0` or `1`, not `true`.
- A headless `sway` seat has no pointer, and `swaymsg seat ... cursor` reaches no window. Testing the mouse takes a client of the `wlr-virtual-pointer` protocol.
- `./waf configure` expects a built pengine beside the repository, or `--pengine-dir`. After an engine change run `make` in pengine. If waf does not relink, remove `build/src/gx_head/guitarix`.
- Test it under headless `sway` (`WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1`) with a private `XDG_RUNTIME_DIR`. Without a Wayland seat, as in headless weston, pway breaks the connection and pengine loops forever.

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
| `src/gx_head/engine/gx_high_gain.cpp` | The High Gain amp: tube stages, tone stack, power amp (unit `highgain`) |
| `src/gx_head/engine/gx_circuit.cpp` | Solver for the resistor and capacitor networks between its stages |

- `gx_main_window.cpp` opens the studio window. The classic window stays reachable from it.
- A knob is bound to an engine parameter by its string ID (`KnobSpec`).
- The Gain and Output knobs use `ui.studio_gain` and `ui.studio_output`. `AmpFollower` (`gx_amp_design.cpp`) maps them to engine parameters and matches the output level, whoever changes them. Rules that must hold without a window belong there, not in a widget.
- Knob and lamp positions in `gx_knob_panel.cpp` must match the coordinates in the render script.
- The NAM amp (`capture` in `AmpDesign`) uses `nam_colors` instead of the cabinet colors and maps Gain to `nam.input`.
- NAM Capture and the High Gain amps can load a cabinet impulse. `load_impulse` normalizes its energy and `impulse_trim` matches it to the built-in cabinets.
- A new amp needs an entry in `amp_designs`, a style with the same key in the render script, a cabinet color and higher upper limits for `ui.studio_amp` and `ui.studio_cabinet_color` in `machine.cpp`.
- New source files and artwork are listed in `src/gx_head/wscript`.

Render the artwork after editing the script:

```sh
blender -b -P tools/render_studio_art.py -- src/gx_head/builder
```

Name parts and amps to render only those, for example `-- src/gx_head/builder front rhythm`.

## Distortion

The tube models (`tube.select`) give little distortion at moderate settings. In the amps built on them, heavy distortion comes from the pedals.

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

## High Gain amp

- `highgain` is a mono rack unit placed before `ampstack`, used with `tube.select` set to `noamp` and the tone stack off.
- Stage and network values come from a 5150 II lead channel schematic. Voicing Thick (`highgain.voicing`, `voicings` table) uses the original 5150 values and gets 1.5 dB more in `match_level`. Networks are entered as resistors and capacitors in `gx_high_gain.cpp`.
- The 12AX7 model idles about 12% below the plate voltages printed on a related schematic. The power amp is a feedback soft clipper.
- Schematics and captures are the user's files in `/root/amps` and stay out of the repository.
- Compared with a Gain 5 lead capture on a synthetic chug with the 4x12 cabinet, High and Presence at 0.9 match the band balance within about 1 dB, except 250-400 Hz and above 6 kHz.

## Testing the GUI

Do not touch the user's running guitarix, sound setup or `~/.config/guitarix`.
Use `Xvfb`, a private dummy server (`jackd -n NAME -d dummy` with `JACK_DEFAULT_SERVER=NAME`) and a temporary `HOME` that contains an empty `.config` directory.

## Conventions

- Clean code over comments.
- `src/gx_head/engine/jsonrpc_methods-generated.cc` changes with the local gperf version. Do not commit that.
- Push with `/scripts/push`.
