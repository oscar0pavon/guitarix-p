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

#include <guitarix.h>

#include "gx_amp_design.h"

namespace gx_studio {

namespace {

const Color dark_ink = {0.07, 0.05, 0.02};
const Color light_ink = {0.91, 0.89, 0.85};

struct Replacement {
    const char *name;
    const char *switch_id;
};

const Replacement replacements[] = {
    {"NAM",              "nam.on_off"},
    {"NAM",              "snam.on_off"},
    {"NAM Multi",        "mnam.on_off"},
    {"RTNeural",         "rtneural.on_off"},
    {"RTNeural",         "srtneural.on_off"},
    {"RTNeural Multi",   "mrtneural.on_off"},
    {"Convolver",        "jconv_mono.on_off"},
};

const std::pair<const char*, const char*> speaker_layouts[] = {
    {"4x12", "4x12"}, {"Marshall", "4x12"}, {"HighGain", "4x12"},
    {"2x12", "2x12"}, {"Twin", "2x12"}, {"AC-30", "2x12"},
    {"1x12", "1x12"}, {"Princeton", "1x12"}, {"A2", "1x12"},
    {"4x10", "4x10"}, {"Bassman", "4x10"},
    {"2x10", "2x10"},
};

void select(gx_engine::GxMachineBase& machine, const char *id, const std::string& value) {
    const value_pair *names = machine.get_parameter(id).getValueNames();
    for (int i = 0; names[i].value_id; ++i) {
        if (value == names[i].value_id) {
            machine.set_parameter_value(id, i);
            return;
        }
    }
    gx_print_warning("studio", Glib::ustring::compose("%1 has no value %2", id, value));
}

} // namespace

const char *const amp_design_id = "ui.studio_amp";
const char *const cabinet_color_id = "ui.studio_cabinet_color";

const std::vector<CabinetColor> cabinet_colors = {
    {"Silver", "clean"},
    {"Tweed", "blues"},
    {"Cream", "rock"},
    {"Red", "metal"},
};

const std::vector<AmpDesign> amp_designs = {
    {"clean", "Crystal Clean", "6V6", "Twin Reverb", "Twin",
     -2, 0.00, 0, 0.50, 0.50, 0.60, 1.0, 2.3, false, dark_ink, {0.2, 0.45, 1.0}},
    {"blues", "Vintage Blues", "pre 12AT7/ master 6V6", "Bassman", "Bassman",
     -4, 0.25, 30, 0.55, 0.60, 0.55, 1.0, -10.1, false, dark_ink, {1.0, 0.55, 0.05}},
    {"rock", "Classic Rock", "pre 12ax7/ master 6V6", "JCM-800", "Marshall",
     -8, 0.35, 60, 0.50, 0.65, 0.60, 1.5, -17.4, false, dark_ink, {1.0, 0.12, 0.06}},
    {"metal", "Modern Metal", "pre 12ax7/ push-pull 6V6", "Mesa Boogie", "4x12",
     4, 0.55, 100, 0.35, 0.55, 0.70, 3.0, -17.4, true, light_ink, {1.0, 0.12, 0.06}},
};

std::string head_artwork(const AmpDesign& design) {
    return std::string("studio_head_") + design.key + ".png";
}

std::string front_artwork(gx_engine::GxMachineBase& machine) {
    const CabinetColor& color = cabinet_colors.at(machine.get_parameter_value<int>(cabinet_color_id));
    return std::string("studio_front_") + color.key + ".png";
}

std::string speaker_artwork(gx_engine::GxMachineBase& machine) {
    const int index = machine.get_parameter_value<int>("cab.select");
    const std::string model = machine.get_parameter("cab.select").getValueNames()[index].value_id;
    std::string layout = "4x12";
    for (const auto& entry : speaker_layouts) {
        if (model == entry.first) {
            layout = entry.second;
        }
    }
    return "studio_speakers_" + layout + ".png";
}

const AmpDesign& current_design(gx_engine::GxMachineBase& machine) {
    return amp_designs.at(machine.get_parameter_value<int>(amp_design_id));
}

void apply_design(gx_engine::GxMachineBase& machine, int index) {
    const AmpDesign& design = amp_designs.at(index);
    select(machine, "tube.select", design.tubes);
    select(machine, "amp.tonestack.select", design.tonestack);
    select(machine, "cab.select", design.cabinet);

    const std::pair<const char*, float> knobs[] = {
        {"amp2.stage1.Pregain", design.gain},
        {"gxdistortion.drive", design.drive},
        {"gxdistortion.wet_dry", design.distortion_mix},
        {"amp.tonestack.Bass", design.bass},
        {"amp.tonestack.Middle", design.middle},
        {"amp.tonestack.Treble", design.treble},
        {"con.Level", design.presence},
        {"amp2.stage2.gain1", design.master},
    };
    for (const auto& knob : knobs) {
        machine.set_parameter_value(knob.first, knob.second);
    }
    for (const Replacement& module : replacements) {
        if (machine.parameter_hasId(module.switch_id)) {
            machine.set_parameter_value(module.switch_id, false);
        }
    }
    machine.set_parameter_value("amp.tonestack.on_off", true);
    machine.set_parameter_value("con.on_off", true);
    machine.set_parameter_value("cab.on_off", true);
    machine.set_parameter_value("noise_gate.on_off", design.noise_gate);
    machine.set_parameter_value(cabinet_color_id, index);
    machine.set_parameter_value(amp_design_id, index);
}

std::string active_replacements(gx_engine::GxMachineBase& machine) {
    std::string names;
    for (const Replacement& module : replacements) {
        if (machine.parameter_hasId(module.switch_id) &&
            machine.get_parameter_value<bool>(module.switch_id)) {
            names += (names.empty() ? "" : ", ") + std::string(module.name);
        }
    }
    return names;
}

} // namespace gx_studio
