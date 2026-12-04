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
- [x] Gigs: save and load a sound under a name (one gig is one sound; they replace presets)
- [ ] Delete and rename gigs
- [ ] Load the last gig and view on start
- [ ] Show that the loaded gig has unsaved changes
- [x] 3D cabinets under the head (slant, vertical, wide, small) and real time ambient occlusion
- [ ] Judge the cabinet shapes and the occlusion strength by eye
- [x] Head only view and full gig view
- [ ] Check for audio dropouts while the window is moving (GPU about 35%, 11% idle)
- [ ] Own `.wav` cabinets in the selector
- [x] Top bar: input, gate, output, meters, mute
- [x] Bright switch of Crystal Clean, power switch on the lamp
- [x] Floating Amp and Cab panels: tubes, voicing, mode, cabinet on/off and color
- [x] Load NAM captures and cabinet impulses from a file list
- [x] Overdrive and Distortion pedals in a view of their own
- [ ] Cables and a floor under the stack and pedals
- [ ] NAM head color
- [ ] Close the file list with Esc
- [x] Knob labels and scale dots
- [x] Show the value while turning a knob
- [x] Generated textures on the Modern Metal head and the 4x12: croc leather, brushed faceplate, woven cloth, round edges
- [ ] Textures on the other heads, cabinets and pedals
- [x] White pointer knobs on the Modern Metal head
- [x] Each cabinet shape its own materials; covering and cloth in the Cab panel, saved with the gig
- [ ] Judge the cabinet materials and the brighter Modern Metal head by eye
- [ ] Scratched chrome, floor and cables, studio lighting
- [ ] Interface to read and set parameters and read the meters
- [ ] Draw only when something changes (it draws at 30 frames a second, 10 when idle)
- [ ] pengine: `pe_vk_swch_choose_surface_format` loops forever when the surface query fails (`u8` counter)
- [ ] Free the models, lights and shadow map before pengine closes (validation reports them)
- [ ] pway: skip the data device when the compositor has no seat

## Removing the studio window
The classic window stays. In this order:
1. [x] Move the logic the studio window carried into `AmpFollower`
2. [x] Gigs, with keyboard input for their names
3. [x] Input, gate, meters and mute
4. [x] Tubes, High Gain voicing, Combo Rhythm mode, Bright and power switch, cabinet on/off and color, "Also in the chain" warning
5. [x] File list drawn with pfonts, then NAM captures and cabinet impulses
6. [x] Pedals
7. [x] Pengine window by default, closing it quits, startup errors visible, delete the studio window

## Pedal board
- [ ] Judge the pedal settings of each amp by ear with a real guitar
- [ ] Check noise and feedback on Modern Metal
- [ ] Compressor, chorus or phaser, delay and reverb

## High Gain amp
- [ ] Judge Combo Rhythm (clean and crunch) by ear
- [ ] It distorts less than the Gain 5 lead capture at the same input level
- [ ] Judge the Thick voicing by ear
- [ ] Own name and artwork (it reuses the Modern Metal artwork)
- [ ] Model the bias shift when a grid draws current
- [ ] Switches for tighter bass, less fizz and more mids

## Sound
- [ ] Judge the tube amps and the cabinets by ear with a real guitar
- [ ] Find why an existing config still plays up to 2.4 dB quieter than a fresh one
- [ ] Check that Modern Metal chugs no longer sound like a bass
- [ ] Keep effects switched on by the user when choosing an amp (choosing an amp switches them off)
- [ ] Match the level when the tubes are changed by hand

## Verify
- [ ] Sound with the amp head knobs
- [ ] Switching between several presets
- [ ] Mute button silences the output
- [ ] `./waf install` includes the artwork and the installed build starts

## Left from the studio window
- [ ] NAM head color
- [ ] Cabinet Level, Bass and Treble knobs
- [ ] Keyboard shortcuts
- [ ] MIDI learn on the knobs
- [ ] Tuner
- [ ] Pages for EQ and effects
- [ ] Report a missing Vulkan device instead of crashing

## Look
- [ ] Different shapes and knob styles per amp
- [ ] Proportions: larger head and knobs, smaller cabinet
- [ ] Final name and logo

## NAM
- [ ] Match the level of other captures, only one was measured
- [ ] Tone knobs start switched off; find a tone control that is flat at noon
- [ ] Previous and next capture buttons
- [ ] Capture sets for a real gain knob
- [ ] Never add captures to the repository without a license that allows it
