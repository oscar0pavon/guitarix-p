/*
 * Copyright (C) 2026 Oscar Pavon
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

#pragma once

#include <string>
#include <vector>

#include "gx_knob.h"

namespace gx_engine { class GxJConvSettings; }

namespace gx_studio {

struct Range {
    float low;
    float high;

    float at(float position) const { return low + position * (high - low); }
};

struct PedalSetting {
    bool on;
    float drive;
};

struct AmpDesign {
    const char *key;
    const char *name;
    const char *tubes;
    const char *tonestack;
    const char *cabinet;
    Range preamp;
    Range drive;
    float gain;
    float distortion_mix;
    float bass;
    float middle;
    float treble;
    float presence;
    PedalSetting overdrive;
    PedalSetting distortion;
    float level;
    bool noise_gate;
    bool full_controls;
    Color ink;
    Color lamp;
    bool capture;
    bool high_gain;
    bool rhythm;
};

struct CabinetColor {
    const char *name;
    const char *key;
};

extern const char *const amp_design_id;
extern const char *const cabinet_color_id;
extern const char *const studio_gain_id;
extern const char *const nam_color_id;
extern const char *const impulse_id;
extern const std::vector<CabinetColor> nam_colors;
extern const char *const studio_output_id;
extern const std::vector<CabinetColor> cabinet_colors;
extern const std::vector<AmpDesign> amp_designs;

std::string head_artwork(gx_engine::GxMachineBase& machine, const AmpDesign& design);
void load_capture(gx_engine::GxMachineBase& machine, const std::string& path);
std::string capture_name(gx_engine::GxMachineBase& machine);
void load_impulse(gx_engine::GxMachineBase& machine, const std::string& path);
void use_impulse(gx_engine::GxMachineBase& machine, bool on);
const gx_engine::GxJConvSettings& impulse_settings(gx_engine::GxMachineBase& machine);
std::string front_artwork(gx_engine::GxMachineBase& machine);
std::string speaker_artwork(gx_engine::GxMachineBase& machine);
bool takes_impulse(const AmpDesign& design);
// the switches behind the power lamp of the current amp
std::vector<const char*> power_switches(gx_engine::GxMachineBase& machine);
bool is_powered(gx_engine::GxMachineBase& machine);
void toggle_power(gx_engine::GxMachineBase& machine);
// the bright switch of the amps without full controls
bool is_bright(gx_engine::GxMachineBase& machine);
void toggle_bright(gx_engine::GxMachineBase& machine);
void set_cabinet(gx_engine::GxMachineBase& machine, bool on);
// index in the built-in cabinets, -1 while none of them is in use
int selected_cabinet(gx_engine::GxMachineBase& machine);
void choose_cabinet(gx_engine::GxMachineBase& machine, int index);
void match_level(gx_engine::GxMachineBase& machine);
void apply_gain(gx_engine::GxMachineBase& machine);
const AmpDesign& current_design(gx_engine::GxMachineBase& machine);
void apply_design(gx_engine::GxMachineBase& machine, int index);
std::string active_replacements(gx_engine::GxMachineBase& machine);

// Keeps the engine in step with the ui.studio_* parameters and matches the
// output level, whoever changes them. One is needed while any window is open.
class AmpFollower: public sigc::trackable {
public:
    explicit AmpFollower(gx_engine::GxMachineBase& machine);

private:
    gx_engine::GxMachineBase& machine;

    void follow_gain();
    void follow_level();
};

} // namespace gx_studio
