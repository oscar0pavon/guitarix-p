# Guitarix, personal fork

The goal is a realistic amp-style GUI on top of the guitarix audio engine. The existing engine modules stay unchanged; the fork adds its own.
Open work is listed in [TODO.md](TODO.md).

## Build and run

All commands run from `trunk/`.

```sh
./waf build -j32
./build/src/gx_head/guitarix -B src/gx_head/builder
```

`-B` loads the models from the source tree. `/usr/bin/guitarix` is the installed build and does not include local changes.

## Amp window

The main window, drawn with pengine, pway and pfonts, in the same program. `mainAmp` (`gx_main.cpp`) runs it with the engine on a Glib loop, without GTK or `MainWindow`; whatever the engine needs at startup belongs there. There is no GTK in the program: the old window, the remote engine and their glade files were removed. `libgxw`, `libgxwmm`, `rcstyles`, `pygxw` and `glade-gxw` stay in the tree but are not built. Without a Wayland seat, or when models fail to load, guitarix exits with an error. Closing the amp window quits.

- C code in `src/gx_window`, built as a library. `gx_window.h` is its whole interface; C++ never includes pengine headers.
- `gx_amp_scene.c` draws the amp. `gx_camera.c` has the right handed matrices of its own, because the models are Z up and face -Y, and glides between the views (`GLIDE_SECONDS`).
- `tools/export_studio_models.py` writes the `studio3d_*` files in `src/gx_head/builder` (heads, knobs, a layout per amp, light panorama) from the shapes in `studio_shapes.py`. Materials are flat unless named in `MATERIALS` of `studio_textures.py`, which makes the tiling `studio3d_tex_*.png` files and gives the models their texture coordinates; the Modern Metal head (style `textured`) names its files in its GLB. Run `blender -b -P tools/export_studio_models.py -- src/gx_head/builder`.
- Knob names are drawn with pfonts (`pengine/text.h`) over the models; there are two fonts, one for the flat controls that follows the window and one for the names on the head that follows its size, loaded again when either changes. The scale dots are geometry printed on the faceplate by the export script. `studio3d_label.ttf` links to the repository's Roboto Condensed Bold.
- pengine ignores glTF node transforms, so the export bakes them into the vertices.
- `gx_amp_selector.c` draws the flat icons with pfonts rectangles. Its `cabs` table and `GX_CAB_COUNT` follow `cabinet_models`. Its `amps` table, `AMPS` in the export script and `GX_AMP_COUNT` follow `amp_designs`; the knobs of each head are in the export script.
- A rig is a preset in the bank `Rigs` (`gx_rigs.cpp`). Presets skip `ui.studio_gain` and `ui.studio_output`, so a rig keeps them in `ui.rig_gain` and `ui.rig_output`; only `Rigs::load` reads those. `gx_rig_bar.c` draws the controls and takes typed text through `pe_input_text`.
- `gx_top_bar.c` draws the flat Input, Gate and Output knobs, meters and Mute. Its knobs are ordinary `GxKnobName` entries. Meters do not count in `changes`, so they alone keep the idle frame rate.
- Custom choices go in the floating Amp and Cab panels (`gx_options.c`), not on the rig view. The host sends them as `GxOption`s, from `PengineWindow::show_options`.
- The lamp and Bright are clicked on the faceplate (`gx_faceplate.c`); the logic is `toggle_power` and `toggle_bright` in `gx_amp_design.cpp`.
- A cabinet is one model per shape. `gx_cab_materials.c` paints and textures its parts by material name (`covering`, `cloth`, `piping`) from `ui.rig_cab_color`, `ui.rig_cab_covering` and `ui.rig_cab_cloth`, 0 for the shape's own. Its tables follow the name lists in `gx_pengine_window.cpp`. Textures are swapped in `gx_amp_scene_update`, before the frame is recorded.
- A model of a single material has no parts in pengine and `load_model` rejects it; the window then draws nothing and says which file on stderr.
- `gx_file_list.c` is the file browser. The window only shows names; the host lists the folder and loads what `pick` names. NAM loads on a timer, so `check_capture` looks at `nam.loadfile` later.
- `gx_window_show_cab(GX_CAB_COUNT)` means an impulse is the cabinet: a 4x12 with no icon selected.
- The pedals are loaded as amps are (`studio3d_pedal_<key>.layout`). They stand on a board with cables (`unit_matrix`, `board_matrix`, `cable_matrix`); the pedals view is the camera over that board, and only there do they work (`in_reach`). A new pedal needs an entry in `pedal_kinds` and `PEDALS`; `GX_PEDALS` counts them (new ones go last, rigs store their numbers) and the board has two rows of `BOARD_COLUMNS` places, filled from the upper left, which `BOARD_COLUMNS`, `BOARD_SLOT` and `BOARD_ROW` in the export script follow.
- The board's order is `ui.rig_pedal_1` to `_8` (a pedal's number plus one, 0 for none), packed from the left. `pedal_units` in `gx_amp_design.cpp` follows `pedal_kinds`; `place_pedals` puts the units in that order, each side of the amp by itself (Delay `dide` and Reverb `freeverb` after it, guitarix defaults them to before).
- `gx_pedal_panel.c` is the shelf and the dragging. The shelf groups the drives and the effects, four of each (`shelf`); its tray and small pedals are models the scene stands right before the camera (`draw_shelf`), under the flat frame and names; the scene shows the new order while dragging and the host gets it on release (`arrange`). A pedal not on the board is switched off, and choosing an amp does not bring it back.
- The rig view starts turned a little (`RIG_YAW_DEGREES`) to show depth; dragging its empty part moves the camera (`gx_camera_orbit`) and a double click returns. The head view is straight.
- In the rig view the board peeks in beside the cabinet, on a rug. `cab_lifts`, `cab_forward` and `floors` (`gx_amp_scene.c`) seat each cabinet shape under the head and follow the exported shapes (`HEAD_BACK`, `CAB_BACK`, `SLANT_DEGREES`).
- Three views, `GxView`: the head alone, the rig and the pedals, all of one scene. Each has a row in `framings` (`gx_camera.c`); the cabinet icons only exist in the rig view. Names on the models are hidden while the camera moves.
- The window draws at 30 frames a second and drops to 10 when nothing changes; full rate took most of the GPU. Anything new the host shows must count in `changes`.
- To measure the GPU load of the window alone, read `drm-engine-gfx` in `/proc/PID/fdinfo`.
- Heads and cabinets this fork added are lettered Guitarix-P (`FORK_NAME`, `maker` in `studio_shapes.py`); only the amps on what came with guitarix (the four tube model amps and NAM Capture) say Guitarix.
- Cabinet shapes are `CABINETS` in the export script; the `cabs` table in `gx_amp_selector.c` gives each cabinet model its shape.
- Ambient occlusion is pengine's (`pe_shadow_map_occlude`): a second map holds the depth the camera sees. `OCCLUSION_RADIUS` in `gx_amp_scene.c` sets its reach, 0 turns it off.
- Memory is locked with `MCL_ONFAULT` (`set_memory_allocation`), only the pages in use. Without it everything mapped stayed resident, 1.3 GB.
- The models fill much of `ENGINE_MEMORY` (384 MB); when it runs out the window stays black and pengine prints `Array growth failed` and hangs. The message is lost in a redirected log unless run with `stdbuf -oL`.
- It runs on its own thread. `PengineWindow` (`src/gx_head/gui/gx_pengine_window.cpp`) is the only code that touches the engine, on the Glib main loop: the window asks through `GxWindowHost` and a `Glib::Dispatcher`. It closes the window on `GxExit::signal_exit`, because guitarix quits with `_exit()`.
- A working knob needs a `GxKnobName`, its name in `knob_names` (as in the layout file) and a parameter in `bindings`. Gain is also followed by `apply_gain`. A switched off knob is lit by `dim_lights` and its name faded.
- The guitarix JSON-RPC `set` (`-p PORT`) takes switches as `0` or `1`, not `true`.
- A headless `sway` seat has no pointer, and `swaymsg seat ... cursor` reaches no window. Testing the mouse takes a client of the `wlr-virtual-pointer` protocol, started before guitarix.
- `./waf configure` expects a built pengine beside the repository, or `--pengine-dir`. After an engine change run `make` in pengine. If waf does not relink, remove `build/src/gx_head/guitarix`.
- Test it under headless `sway` (`WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1`) with a private `XDG_RUNTIME_DIR`. Without a Wayland seat, as in headless weston, pway breaks the connection and pengine loops forever.

## Amp logic

| File | Content |
|---|---|
| `src/gx_head/gui/gx_pengine_window.cpp` | What the amp window shows and does to the engine |
| `src/gx_head/gui/gx_amp_design.cpp` | The selectable amps: sound settings, cabinets, level matching |
| `src/gx_head/gui/gx_rigs.cpp` | Saving and loading rigs |
| `src/gx_head/engine/gx_high_gain.cpp` | The High Gain amp: tube stages, tone stack, power amp (unit `highgain`) |
| `src/gx_head/engine/gx_rectifier.cpp` | The Rectifier amp: five stages, a tone stack per channel, power amp (unit `rectifier`) |
| `src/gx_head/engine/gx_triple.cpp` | The Triple Lead amp (EVH 5150 III 50W, unit `triple`) |
| `src/gx_head/engine/gx_circuit.cpp` | Solver for the resistor and capacitor networks between its stages |

- A knob is bound to an engine parameter by its string ID (`bindings`).
- The Gain and Output knobs use `ui.studio_gain` and `ui.studio_output`. `AmpFollower` (`gx_amp_design.cpp`) maps them to engine parameters and matches the output level, whoever changes them. Rules that must hold without a window belong there.
- The NAM amp (`capture` in `AmpDesign`) maps Gain to `nam.input`.
- NAM Capture, the High Gain amps, the Rectifier and Triple Lead can load a cabinet impulse. `load_impulse` normalizes its energy and `impulse_trim` matches it to the built-in cabinets.
- A new amp needs an entry in `amp_designs`, in `AMPS` of the export script and in the `amps` table of `gx_amp_selector.c`, and a higher upper limit for `ui.studio_amp` in `machine.cpp`.
- The `ui.studio_*` names are from the window this one replaced; saved presets and rigs use them. `ui.studio_nam_color` and `ui.studio_cabinet_color` are only kept so that old presets load.
- An amp with an engine of its own also needs its parameters in `bindings`, its knobs in `GxKnobName` and `knob_names`, its Gain target in `gx_rigs.cpp` and its mode trims in `gx_amp_design.cpp`.
- New source files and models are listed in `src/gx_head/wscript`.
- The export script rewrites every model and texture; restore the ones that were not meant to change.
- Configure with `./waf configure --prefix=/usr --includeresampler --includeconvolver --optimization`.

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

## Rectifier amp

- `rectifier` is the two channel Dual Rectifier, a mono rack unit like `highgain`, sharing its `TriodeStage`.
- Values come from `/root/amps/boogie_dualrectifier.pdf`. The `switches` table in `gx_rectifier.cpp` follows its switching table (LDR numbers) and `mode_names`; `rectifier_trims` in `gx_amp_design.cpp` matches the mode levels.
- A cleaner redraw of the preamp gives 220k treble pots and 100k for the treble rolloff resistor; the code keeps 250k and 10k.
- Sag (`PowerSupply`, `rectifier.diodes`, `rectifier.supply`) and the speaker impedance (`build_speaker`, damped by the mode's feedback) are estimates, not from a schematic.
- Captures of a Rectifier are in `/root/Downloads/guitar_amp`, knob settings unknown. With the knobs fitted, a synthetic chug through a V30 4x12 impulse matches their band balance within 0.7 to 1.3 dB on average (Orange Modern or Red Normal, Bass at maximum). Ours has less 1.6-3.2 kHz and 250-400 Hz than the rhythm captures.
- Not modelled: effects loop, 6L6/EL34 choice.
- The head uses its own lettering, no maker's logo.
- It starts in Orange Modern with the knobs near the capture fit.
- An amp that takes impulses starts with `~/.local/share/guitarix/cabinets/<key>.wav` if that exists (`own_cabinet`); the user's `recto.wav` is a V30 4x12 that stays out of the repository.

## Triple Lead amp

- `triple` has the three channels of the 5150 III 50W (`triple.mode` green, blue, red), from `/root/amps/fender_evh-5150-iii_50w_rev.e_sch.pdf`, with High Gain's `PowerAmp` for the same feedback layout. `triple_trims` matches the channel levels.
- `TripleAmp::measure` gives the schematic's AC test points. Channel 1 matches within 2.4 dB at every stage if its two TP5 values are swapped, except preamp out (+4 dB). Channels 2 and 3, tested at "Gain 1/4", are 15 to 19 dB hotter from the Gain pot on; that pot position or taper is unexplained.
- Not compared with a capture. Not modelled: effects loop and its buffers, sag. Channels 1 and 2 share the tone knobs with channel 3 here.
- `AmpDesign::module` names the engine of the Rectifier and the Triple Lead; they share the code that selects and drives them.

## Testing the GUI

Do not touch the user's running guitarix, sound setup or `~/.config/guitarix`.
Use `Xvfb`, a private dummy server (`jackd -n NAME -d dummy` with `JACK_DEFAULT_SERVER=NAME`) and a temporary `HOME` that contains an empty `.config` directory.

## Conventions

- Clean code over comments.
- `src/gx_head/engine/jsonrpc_methods-generated.cc` changes with the local gperf version. Do not commit that.
- Push with `/scripts/push`.
