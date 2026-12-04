# TODO

## Next
In this order:
1. [x] Play High Gain with a real guitar (sounds good)
2. [x] Test loading a cabinet impulse (`.wav`) and match its level
3. [ ] Offer the cabinet impulse on the tube amps (High Gain, Combo Rhythm and NAM Capture have it)
4. [ ] Bring High Gain closer to the capture, guided by step 1
5. [ ] Studio presets with Save and Save As

## Pengine window
- [x] Empty window opened by `guitarix --pengine`
- [x] Classic Rock head in 3D with real time shadows
- [x] Gain and Master turn and control the engine
- [ ] Play it with a real guitar
- [x] Bass, Mid, Treble, Presence and Depth
- [x] Dim the knobs of a switched off tone stack or presence
- [ ] Switch them by clicking the name
- [x] Amp selector, the head and its knobs follow the selected amp
- [ ] Top bar: input, gate, presets, output
- [ ] Bright switch of Crystal Clean, power switch on the lamp
- [ ] NAM: cabinet color, loading a capture and a cabinet impulse
- [x] Knob labels and scale dots
- [x] Show the value while turning a knob
- [ ] Bake textures and ambient occlusion, compare with the studio window render
- [ ] Classic Rock cabinet
- [ ] Interface to read and set parameters and read the meters
- [ ] Draw only when something changes, or follow vsync (it sleeps 16 ms per frame now)
- [ ] Reopen after closing it
- [ ] pengine: `pe_vk_swch_choose_surface_format` loops forever when the surface query fails (`u8` counter)
- [ ] Free the models, lights and shadow map before pengine closes (validation reports them)
- [ ] pway: skip the data device when the compositor has no seat

## Pedal board
- [ ] Judge the pedal settings of each amp by ear with a real guitar
- [ ] Check noise and feedback on Modern Metal
- [ ] Compressor, chorus or phaser, delay and reverb

## Studio presets
- [ ] Own `Studio` bank with one factory preset per amp
- [ ] Save and Save As in the top bar
- [ ] A preset holds amp, tubes, tone stack, cabinet, color, gate and knobs
- [ ] Keep Input and Output fixed when switching (proposed, not decided)
- [ ] List only Studio presets in the studio window, old banks stay in Classic view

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
- [ ] Cabinet and Color lists in the studio window
- [ ] Switching between several presets
- [ ] Mute button silences the output
- [ ] `./waf install` includes the artwork and the installed build starts

## Studio window
- [ ] Cabinet Level, Bass and Treble knobs
- [ ] Keyboard shortcuts, including preset keys
- [ ] MIDI learn on the knobs
- [ ] Tuner
- [ ] Pages for pedals, EQ and effects
- [ ] New screenshot for the README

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
