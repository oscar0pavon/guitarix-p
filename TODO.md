# TODO

## Next
In this order:
1. [x] Play High Gain with a real guitar (sounds good)
2. [x] Test loading a cabinet impulse (`.wav`) and match its level
3. [ ] Offer the cabinet impulse on the tube amps (High Gain, Combo Rhythm and NAM Capture have it)
4. [ ] Bring High Gain closer to the capture, guided by step 1

## Pengine window
- [x] Empty window opened by `guitarix --pengine`
- [x] Classic Rock head in 3D with real time shadows
- [x] Gain and Master turn and control the engine
- [ ] Play it with a real guitar
- [x] Bass, Mid, Treble, Presence and Depth
- [x] Dim the knobs of a switched off tone stack or presence
- [ ] Switch them by clicking the name
- [x] Amp selector, the head and its knobs follow the selected amp
- [x] Cabinet selector
- [x] Rigs: save and load a sound under a name (one rig is one sound; they replace presets)
- [ ] Delete and rename rigs
- [ ] Load the last rig and view on start
- [ ] Show that the loaded rig has unsaved changes
- [x] 3D cabinets under the head (slant, vertical, wide, small) and real time ambient occlusion
- [x] Head only view and full rig view
- [x] Pedal board with cables in the rig view, and a camera the mouse moves a few degrees
- [x] The camera glides between views, and the pedals view is a close-up of the board
- [x] Drag pedals from a floating shelf to build the board
- [x] Compressor, Boost, Chorus and Tremolo, on a second row

More kinds of pedal, all with an engine in guitarix. First:
- [ ] Tabs on the shelf (Drive, Modulation, Space, Utility), as it is full; the board holds eight of the kinds
- [ ] Noise gate (`abgate`; the amps and the Gate knob already use `noise_gate`)
- [ ] Phaser (`phaser_mono`) and flanger (`flanger_mono`)
- [ ] Tuner pedal, needs a live display
- [ ] Graphic EQ (`graphiceq`), needs sliders

Later:
- [ ] Fuzz and dirt: Fuzz Face (`fuzzface`), Big Muff (`bmp`), DS-1 (`bossds1`), MXR Distortion+ (`mxrdist`),
      Rangemaster (`rangem`)
- [ ] Uni-Vibe (`vibe`), ring modulator (`ring_modulator`), bit crusher (`bitdowner`)
- [ ] Zita reverb (`zita_rev1`), reverse and ducking delay (`reversedelay`, `duck_delay`)
- [ ] Wah (`gcb_95`, `rolandwah`), useful only with a way to sweep it, such as a MIDI expression pedal
- [ ] Check for audio dropouts while the window is moving (GPU about 35%, 11% idle)
- [ ] Own `.wav` cabinets in the selector
- [x] Top bar: input, gate, output, meters, mute
- [x] Bright switch of Crystal Clean, power switch on the lamp
- [x] Floating Amp and Cab panels: tubes, voicing, mode, cabinet on/off and color
- [x] Load NAM captures and cabinet impulses from a file list
- [x] Overdrive and Distortion pedals in a view of their own
- [ ] Close the file list with Esc
- [x] Knob labels and scale dots
- [x] Show the value while turning a knob
- [ ] Interface to read and set parameters and read the meters
- [ ] Draw only when something changes (it draws at 30 frames a second, 10 when idle)
- [ ] pengine: `pe_vk_swch_choose_surface_format` loops forever when the surface query fails (`u8` counter)
- [ ] Free the models, lights and shadow map before pengine closes (validation reports them)
- [ ] pway: skip the data device when the compositor has no seat

## Removing the studio window
The classic window and GTK are gone.

- [x] Start the amp window without GTK
- [x] Remove the classic window and its modes from the build, and GTK from `guitarix.h` and `wscript`
- [ ] Tuner, and switching rigs from a footswitch
- [ ] Delete the unbuilt `libgxw`, `libgxwmm`, `rcstyles`, `pygxw`, `glade-gxw` and the skin options
- [ ] Without GTK: errors show only on the terminal, and guitarix quits when JACK does

Done in this order:
1. [x] Move the logic the studio window carried into `AmpFollower`
2. [x] Rigs, with keyboard input for their names
3. [x] Input, gate, meters and mute
4. [x] Tubes, High Gain voicing, Combo Rhythm mode, Bright and power switch, cabinet on/off and color, "Also in the chain" warning
5. [x] File list drawn with pfonts, then NAM captures and cabinet impulses
6. [x] Pedals
7. [x] Pengine window by default, closing it quits, startup errors visible, delete the studio window

## Graphics
Done:
- [x] Generated textures on the Modern Metal head: croc leather, brushed faceplate, round edges
- [x] White pointer knobs on the Modern Metal head
- [x] Each cabinet shape its own materials; covering and cloth in the Cab panel, saved with the rig

To make it more realistic, in this order (measure the GPU load after each):
1. [ ] Floor that catches the shadows and a dim wall behind the stack
2. [ ] Studio lighting: several soft boxes and a rim light
3. [ ] Textures on the other heads (tolex or tweed, grille cloth, faceplates) and paint grain on the pedals
4. [ ] Metal details: scratched chrome, rounder corners and screws, rings at knobs and jacks
5. [ ] Knobs: shading and a base ring on the pointer knobs, knurled skirts and machined caps on the others
6. [ ] Front panel hardware: Bright toggle, rocker power switch, jewel lamp
7. [ ] Speaker and patch cables, scuffs on edges and corners

Needs new work in pengine:
- [ ] Glow around the lamps
- [ ] Reflections on the floor

Also:
- [ ] Judge the cabinet materials and shapes, the Modern Metal head and the occlusion strength by eye
- [ ] NAM head color
- [ ] Different shapes per amp
- [ ] Proportions: larger head and knobs, smaller cabinet
- [ ] Final name and logo

## Pedal board
- [ ] Judge the pedal settings of each amp by ear with a real guitar
- [ ] Check noise and feedback on Modern Metal
- [x] Delay and reverb after the amp
- [ ] Judge delay and reverb by ear
- [ ] Judge compressor, boost, chorus and tremolo by ear
- [ ] A level knob for the compressor, which has no make-up gain parameter
- [ ] Draw the cables as the effects loop the delay and reverb stand for, input on the right of a pedal

## High Gain amp
- [ ] Judge Combo Rhythm (clean and crunch) by ear
- [ ] It distorts less than the Gain 5 lead capture at the same input level
- [ ] Judge the Thick voicing by ear
- [ ] Own name and artwork (it reuses the Modern Metal artwork)
- [ ] Model the bias shift when a grid draws current
- [ ] Switches for tighter bass, less fizz and more mids

## Rectifier amp
- [ ] Judge the five modes by ear with a real guitar
- [x] Compare with captures of a Rectifier
- [x] Rectifier sag (tube or silicon) and Bold/Spongy
- [x] Speaker impedance following each mode's feedback
- [ ] Judge sag and speaker impedance by ear

## Triple Lead amp
- [ ] Judge the three channels by ear with a real guitar
- [ ] Explain the test points at "Gain 1/4" on channels 2 and 3
- [ ] Compare with a capture of a 5150 III

## Metalcore
- [ ] Set up a High Gain sound for it: boost, gate and a V30 impulse
- [ ] Overdrive settings of the Rectifier from the TS808 capture
- [x] Delay and reverb in the pedals view
- [ ] Doubler for a wider sound
- [ ] ENGL and Diezel amps (need schematics or captures)

## Sound
- [ ] Judge the tube amps and the cabinets by ear with a real guitar
- [ ] Find why an existing config still plays up to 2.4 dB quieter than a fresh one
- [ ] Check that Modern Metal chugs no longer sound like a bass
- [ ] Keep effects switched on by the user when choosing an amp (choosing an amp switches them off)
- [ ] Match the level when the tubes are changed by hand

## Verify
- [ ] Listen for a glitch when a pedal or amp is first switched on (memory is now locked as it is first used)
- [ ] Sound with the amp head knobs
- [ ] Switching between several presets
- [ ] Mute button silences the output
- [ ] `./waf install` includes the artwork and the installed build starts

## Left from the studio window
- [ ] Cabinet Level, Bass and Treble knobs
- [ ] Keyboard shortcuts
- [ ] MIDI learn on the knobs
- [ ] Tuner
- [ ] Pages for EQ and effects
- [ ] Report a missing Vulkan device instead of crashing

## NAM
- [ ] Match the level of other captures, only one was measured
- [ ] Tone knobs start switched off; find a tone control that is flat at noon
- [ ] Previous and next capture buttons
- [ ] Capture sets for a real gain knob
- [ ] Never add captures to the repository without a license that allows it
