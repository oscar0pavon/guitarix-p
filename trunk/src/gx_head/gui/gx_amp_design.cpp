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

const std::pair<const char*, const char*> replacements[] = {
    {"NAM",              "nam.on_off"},
    {"NAM",              "snam.on_off"},
    {"NAM Multi",        "mnam.on_off"},
    {"RTNeural",         "rtneural.on_off"},
    {"RTNeural",         "srtneural.on_off"},
    {"RTNeural Multi",   "mrtneural.on_off"},
    {"Convolver",        "jconv_mono.on_off"},
};

struct CabinetModel {
    const char *id;
    const char *speakers;
    float trim;
};

const CabinetModel cabinet_models[] = {
    {"4x12",      "4x12",  -4.7},
    {"2x12",      "2x12",  -5.2},
    {"1x12",      "1x12",   0.4},
    {"4x10",      "4x10",  -0.5},
    {"2x10",      "2x10",   1.2},
    {"HighGain",  "4x12",  -7.8},
    {"Twin",      "2x12",   0.0},
    {"Bassman",   "4x10",  -6.9},
    {"Marshall",  "4x12",  -6.0},
    {"AC-30",     "2x12",  -6.0},
    {"Princeton", "1x12",   9.4},
    {"A2",        "1x12", -17.2},
};

const std::pair<const char*, float> clean_slate[] = {
    {"ts9sim.level", -6.0},
    {"ts9sim.tone", 400},
    {"gx_distortion.gain", 2.0},
    {"gx_distortion.level", 0.01},
    {"gx_distortion.high_gain", 10},
    {"gx_distortion.wet_dry", 100},
    {"cab.Level", 1.0},
    {"cab.bass", 0.0},
    {"cab.treble", 0.0},
    {"amp.fuzz", 0.0},
    {"amp.out_amp", 0.0},
    {"amp.wet_dry", 0.0},
    {"noise_gate.threshold", 0.017},
};

const CabinetModel& current_cabinet(gx_engine::GxMachineBase& machine) {
    const int index = machine.get_parameter_value<int>("cab.select");
    const std::string id = machine.get_parameter("cab.select").getValueNames()[index].value_id;
    for (const CabinetModel& model : cabinet_models) {
        if (id == model.id) {
            return model;
        }
    }
    return cabinet_models[0];
}

void switch_off_effects(gx_engine::GxMachineBase& machine) {
    for (PluginType type : {PLUGIN_TYPE_MONO, PLUGIN_TYPE_STEREO}) {
        const std::vector<std::string> units = machine.get_rack_unit_order(type);
        for (const std::string& unit : units) {
            const gx_engine::Plugin *plugin = machine.pluginlist_lookup_plugin(unit);
            if (unit != "ampstack") {
                machine.set_parameter_value(plugin->id_on_off(), false);
            }
        }
    }
    for (const auto& module : replacements) {
        if (machine.parameter_hasId(module.second)) {
            machine.set_parameter_value(module.second, false);
        }
    }
}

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
const char *const studio_gain_id = "ui.studio_gain";
const char *const studio_output_id = "ui.studio_output";

const std::vector<CabinetColor> cabinet_colors = {
    {"Silver", "clean"},
    {"Tweed", "blues"},
    {"Cream", "rock"},
    {"Red", "metal"},
};

const std::vector<AmpDesign> amp_designs = {
    {"clean", "Crystal Clean", "6V6", "Twin Reverb", "Twin",
     {-10, 6}, {0.0, 0.2}, 0.5, 0, 0.50, 0.50, 0.60, 1.0,
     {false, 0.35}, {false, 0.5},
     5.7, false, false, dark_ink, {0.2, 0.45, 1.0}},
    {"blues", "Vintage Blues", "pre 12AT7/ master 6V6", "Bassman", "Bassman",
     {-20, -4}, {0.0, 0.5}, 0.5, 60, 0.55, 0.60, 0.55, 1.0,
     {true, 0.05}, {false, 0.5},
     9.8, false, true, dark_ink, {1.0, 0.55, 0.05}},
    {"rock", "Classic Rock", "pre 12ax7/ master 6V6", "JCM-800", "Marshall",
     {-6, 12}, {0.3, 0.9}, 0.5, 100, 0.50, 0.65, 0.60, 1.5,
     {false, 0.35}, {true, 0.68},
     -40.9, false, true, dark_ink, {1.0, 0.12, 0.06}},
    {"metal", "Modern Metal", "pre 12ax7/ master 6V6", "Mesa Boogie", "4x12",
     {6, 20}, {0.6, 1.0}, 0.7, 100, 0.35, 0.55, 0.70, 3.0,
     {true, 0.2}, {true, 0.85},
     -58.9, true, true, light_ink, {1.0, 0.12, 0.06}},
};

std::string head_artwork(const AmpDesign& design) {
    return std::string("studio_head_") + design.key + ".png";
}

std::string front_artwork(gx_engine::GxMachineBase& machine) {
    const CabinetColor& color = cabinet_colors.at(machine.get_parameter_value<int>(cabinet_color_id));
    return std::string("studio_front_") + color.key + ".png";
}

std::string speaker_artwork(gx_engine::GxMachineBase& machine) {
    return std::string("studio_speakers_") + current_cabinet(machine).speakers + ".png";
}

void match_level(gx_engine::GxMachineBase& machine) {
    machine.set_parameter_value("cabinettrim.level",
                                current_cabinet(machine).trim + current_design(machine).level +
                                machine.get_parameter_value<float>(studio_output_id));
}

void apply_gain(gx_engine::GxMachineBase& machine) {
    const AmpDesign& design = current_design(machine);
    const float position = machine.get_parameter_value<float>(studio_gain_id);
    machine.set_parameter_value("amp2.stage1.Pregain", design.preamp.at(position));
    machine.set_parameter_value("gxdistortion.drive", design.drive.at(position));
}

const AmpDesign& current_design(gx_engine::GxMachineBase& machine) {
    return amp_designs.at(machine.get_parameter_value<int>(amp_design_id));
}

void apply_design(gx_engine::GxMachineBase& machine, int index) {
    const AmpDesign& design = amp_designs.at(index);
    switch_off_effects(machine);
    for (const auto& setting : clean_slate) {
        machine.set_parameter_value(setting.first, setting.second);
    }
    select(machine, "ts9sim.pp", "pre");
    select(machine, "gx_distortion.pp", "pre");
    machine.set_parameter_value("ts9sim.position", 10);
    machine.set_parameter_value("gx_distortion.position", 12);
    machine.set_parameter_value("ts9sim.drive", design.overdrive.drive);
    machine.set_parameter_value("ts9sim.on_off", design.overdrive.on);
    machine.set_parameter_value("gx_distortion.drive", design.distortion.drive);
    machine.set_parameter_value("gx_distortion.on_off", design.distortion.on);
    select(machine, "tube.select", design.tubes);
    select(machine, "amp.tonestack.select", design.tonestack);
    select(machine, "cab.select", design.cabinet);

    const std::pair<const char*, float> knobs[] = {
        {"gxdistortion.wet_dry", design.distortion_mix},
        {"amp.tonestack.Bass", design.bass},
        {"amp.tonestack.Middle", design.middle},
        {"amp.tonestack.Treble", design.treble},
        {"con.Level", design.presence},
        {"amp2.stage2.gain1", -6.0},
        {studio_output_id, 0.0},
        {studio_gain_id, design.gain},
    };
    for (const auto& knob : knobs) {
        machine.set_parameter_value(knob.first, knob.second);
    }
    machine.set_parameter_value("amp.tonestack.on_off", true);
    machine.set_parameter_value("con.on_off", true);
    machine.set_parameter_value("cab.on_off", true);
    machine.set_parameter_value("noise_gate.on_off", design.noise_gate);
    machine.set_parameter_value(cabinet_color_id, index);
    machine.set_parameter_value(amp_design_id, index);
    apply_gain(machine);
    match_level(machine);
}

std::string active_replacements(gx_engine::GxMachineBase& machine) {
    std::string names;
    for (const auto& module : replacements) {
        if (machine.parameter_hasId(module.second) &&
            machine.get_parameter_value<bool>(module.second)) {
            names += (names.empty() ? "" : ", ") + std::string(module.first);
        }
    }
    return names;
}

} // namespace gx_studio
