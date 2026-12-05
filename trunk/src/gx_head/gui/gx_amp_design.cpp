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
#include <sndfile.hh>

#include "gx_amp_design.h"

namespace gx_studio {

namespace {

std::string module_id(const AmpDesign& design, const char *name) {
    return std::string(design.module) + "." + name;
}

const std::pair<const char*, const char*> replacements[] = {
    {"NAM",              "nam.on_off"},
    {"NAM",              "snam.on_off"},
    {"NAM Multi",        "mnam.on_off"},
    {"RTNeural",         "rtneural.on_off"},
    {"RTNeural",         "srtneural.on_off"},
    {"RTNeural Multi",   "mrtneural.on_off"},
    {"Convolver",        "jconv_mono.on_off"},
    {"High Gain",        "highgain.on_off"},
    {"Rectifier",        "rectifier.on_off"},
    {"Triple Lead",      "triple.on_off"},
};

struct CabinetModel {
    const char *id;
    float trim;
};

const CabinetModel cabinet_models[] = {
    {"4x12",  -4.7},
    {"2x12",  -5.2},
    {"1x12",   0.4},
    {"4x10",  -0.5},
    {"2x10",   1.2},
    {"HighGain",  -7.8},
    {"Twin",   0.0},
    {"Bassman",  -6.9},
    {"Marshall",  -6.0},
    {"AC-30",  -6.0},
    {"Princeton",   9.4},
    {"A2", -17.2},
};

const std::pair<const char*, float> clean_slate[] = {
    {"ts9sim.level", -6.0},
    {"ts9sim.tone", 400},
    {"gx_distortion.gain", 2.0},
    {"gx_distortion.level", 0.01},
    {"gx_distortion.high_gain", 10},
    {"gx_distortion.wet_dry", 100},
    {"dide.bpm", 120},
    {"dide.feedback", 30},
    {"dide.level", 100},
    {"dide.gain", 40},
    {"freeverb.RoomSize", 0.5},
    {"freeverb.damp", 0.5},
    {"freeverb.wet_dry", 25},
    {"compressor.threshold", -30},
    {"compressor.ratio", 3},
    {"compressor.attack", 0.01},
    {"lpbboost.Boost", 0.5},
    {"chorus_mono.level", 0.5},
    {"chorus_mono.freq", 2},
    {"chorus_mono.wet_dry", 50},
    {"tremolo.freq", 5},
    {"tremolo.depth", 0.5},
    {"tremolo.wet_dry", 100},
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

gx_engine::JConvParameter& convolver(gx_engine::GxMachineBase& machine) {
    return dynamic_cast<gx_engine::JConvParameter&>(machine.get_parameter("jconv_mono.convolver"));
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

void select_high_gain(gx_engine::GxMachineBase& machine, const AmpDesign& design) {
    const std::pair<const char*, float> knobs[] = {
        {"highgain.low", design.bass},
        {"highgain.mid", design.middle},
        {"highgain.high", design.treble},
        {"highgain.post", 0.3},
        {"highgain.resonance", 0.5},
        {"highgain.presence", design.presence},
    };
    for (const auto& knob : knobs) {
        machine.set_parameter_value(knob.first, knob.second);
    }
    select(machine, "highgain.channel", design.rhythm ? "clean" : "lead");
    select(machine, "highgain.pp", "pre");
    machine.set_parameter_value("highgain.position", 20);
    machine.set_parameter_value("highgain.on_off", true);
}

void select_module(gx_engine::GxMachineBase& machine, const AmpDesign& design) {
    const bool rectifier = std::string(design.module) == "rectifier";
    const std::pair<const char*, float> knobs[] = {
        {"bass", design.bass},
        {"mid", design.middle},
        {"treble", design.treble},
        {"master", rectifier ? 0.3f : 0.5f},
        {"presence", design.presence},
    };
    for (const auto& knob : knobs) {
        machine.set_parameter_value(module_id(design, knob.first), knob.second);
    }
    if (rectifier) {
        select(machine, "rectifier.mode", "orange_modern");
        select(machine, "rectifier.diodes", "diodes");
        select(machine, "rectifier.supply", "bold");
    } else {
        select(machine, "triple.mode", "red");
        machine.set_parameter_value("triple.resonance", 0.5f);
    }
    select(machine, module_id(design, "pp").c_str(), "pre");
    machine.set_parameter_value(module_id(design, "position"), 20);
    machine.set_parameter_value(module_id(design, "on_off"), true);
}

// an impulse of the user's own that an amp starts with, if it is there
std::string own_cabinet(const AmpDesign& design) {
    const std::string path = Glib::build_filename(
        Glib::get_user_data_dir(), "guitarix", "cabinets", std::string(design.key) + ".wav");
    return takes_impulse(design) && Glib::file_test(path, Glib::FILE_TEST_EXISTS) ? path : "";
}

float unit_energy_gain(SndfileHandle file) {
    std::vector<float> samples(file.frames() * file.channels());
    file.readf(samples.data(), file.frames());
    double energy = 0;
    for (size_t i = 0; i < samples.size(); i += file.channels()) {
        energy += samples[i] * samples[i];
    }
    return energy > 0 ? 1 / std::sqrt(energy) : 1;
}

// in the window's order. Modulation, echoes and reverb follow the amp
struct Pedal {
    const char *unit;
    bool after_amp;
};

const Pedal pedal_units[] = {
    {"ts9sim", false}, {"gx_distortion", false}, {"dide", true}, {"freeverb", true},
    {"compressor", false}, {"lpbboost", false}, {"chorus_mono", true}, {"tremolo", true},
};
const int pedal_kinds = std::size(pedal_units);

std::string slot_id(int slot) {
    return "ui.rig_pedal_" + std::to_string(slot + 1);
}

// the chain on either side of the amp runs as the board does, from the left
void place_pedals(gx_engine::GxMachineBase& machine) {
    const std::vector<int> board = board_pedals(machine);
    for (int slot = 0; slot < static_cast<int>(board.size()); ++slot) {
        const Pedal& pedal = pedal_units[board[slot]];
        const std::string unit = pedal.unit;
        select(machine, (unit + ".pp").c_str(), pedal.after_amp ? "post" : "pre");
        machine.set_parameter_value(unit + ".position",
                                    pedal.after_amp ? 100 + 10 * slot : 10 + slot);
    }
}

bool on_board(gx_engine::GxMachineBase& machine, int pedal) {
    const std::vector<int> board = board_pedals(machine);
    return std::find(board.begin(), board.end(), pedal) != board.end();
}

} // namespace

const char *const amp_design_id = "ui.studio_amp";
const char *const studio_gain_id = "ui.studio_gain";
const char *const impulse_id = "ui.studio_impulse";
const float impulse_trim = -8.6;
const float thick_voicing_trim = 1.5;
const float crunch_trim = -3;
const float bright_treble = 5;
// in the order of rectifier.mode and triple.mode
const float triple_trims[] = {5.0, 0.2, 0};
const float rectifier_trims[] = {0.3, 2.5, 0.1, 0, 2.5};

namespace {

float channel_trim(gx_engine::GxMachineBase& machine) {
    const AmpDesign& design = current_design(machine);
    if (design.module) {
        const int mode = machine.get_parameter_value<int>(module_id(design, "mode"));
        return std::string(design.module) == "rectifier" ? rectifier_trims[mode] : triple_trims[mode];
    }
    if (!design.high_gain) {
        return 0;
    }
    if (design.rhythm) {
        const int channel = machine.get_parameter_value<int>("highgain.channel");
        return channel == 2 ? crunch_trim : 0;
    }
    return machine.get_parameter_value<int>("highgain.voicing") ? thick_voicing_trim : 0;
}

} // namespace

const char *const studio_output_id = "ui.studio_output";

const std::vector<AmpDesign> amp_designs = {
    {"clean", "Crystal Clean", "6V6", "Twin Reverb", "Twin",
     {-10, 6}, {0.0, 0.2}, 0.5, 0, 0.50, 0.50, 0.60, 1.0,
     {false, 0.35}, {false, 0.5},
     5.7, false, false},
    {"blues", "Vintage Blues", "pre 12AT7/ master 6V6", "Bassman", "Bassman",
     {-20, -4}, {0.0, 0.5}, 0.5, 60, 0.55, 0.60, 0.55, 1.0,
     {true, 0.05}, {false, 0.5},
     9.8, false, true},
    {"rock", "Classic Rock", "pre 12ax7/ master 6V6", "JCM-800", "Marshall",
     {-6, 12}, {0.3, 0.9}, 0.5, 100, 0.50, 0.65, 0.60, 1.5,
     {false, 0.35}, {true, 0.68},
     -40.9, false, true},
    {"metal", "Modern Metal", "pre 12ax7/ master 6V6", "Mesa Boogie", "4x12",
     {6, 20}, {0.6, 1.0}, 0.7, 100, 0.35, 0.55, 0.70, 3.0,
     {true, 0.2}, {true, 0.85},
     -58.9, true, true},
    {"nam", "NAM Capture", "noamp", "JCM-800", "4x12",
     {-12, 12}, {0.0, 0.0}, 0.5, 0, 0.50, 0.50, 0.50, 1.0,
     {false, 0.35}, {false, 0.5},
     0.0, false, true, true},
    {"metal", "High Gain", "noamp", "JCM-800", "4x12",
     {0.0, 1.0}, {0.0, 0.0}, 0.5, 0, 0.50, 0.50, 0.90, 0.90,
     {false, 0.35}, {false, 0.5},
     -1.4, true, true, false, true},
    {"rhythm", "Combo Rhythm", "noamp", "JCM-800", "1x12",
     {0.0, 1.0}, {0.0, 0.0}, 0.4, 0, 0.50, 0.50, 0.60, 0.50,
     {false, 0.35}, {false, 0.5},
     -1.4, false, true, false, true, true},
    {"recto", "Rectifier", "noamp", "JCM-800", "4x12",
     {0.0, 1.0}, {0.0, 0.0}, 0.6, 0, 0.90, 0.60, 0.80, 0.30,
     {false, 0.35}, {false, 0.5},
     -6.6, true, true, false, false, false, "rectifier"},
    {"triple", "Triple Lead", "noamp", "JCM-800", "4x12",
     {0.0, 1.0}, {0.0, 0.0}, 0.5, 0, 0.60, 0.50, 0.60, 0.50,
     {false, 0.35}, {false, 0.5},
     -5.6, true, true, false, false, false, "triple"},
};

void load_capture(gx_engine::GxMachineBase& machine, const std::string& path) {
    machine.set_parameter_value("nam.loadpath", std::string());
    machine.set_parameter_value("nam.loadpath", Glib::path_get_dirname(path));
    const std::string name = Glib::path_get_basename(path);
    const std::vector<Glib::ustring>& files = machine.get_file_list("nam.flist");
    for (size_t i = 1; i < files.size(); ++i) {
        if (files[i] == name) {
            machine.set_parameter_value("nam.flist", 0.0f);
            machine.set_parameter_value("nam.flist", static_cast<float>(i));
            return;
        }
    }
    gx_print_warning("studio", "cannot load " + path);
}

const gx_engine::GxJConvSettings& impulse_settings(gx_engine::GxMachineBase& machine) {
    return convolver(machine).get_value();
}

void use_impulse(gx_engine::GxMachineBase& machine, bool on) {
    machine.set_parameter_value(impulse_id, on);
    if (on) {
        select(machine, "jconv_mono.pp", "post");
        machine.set_parameter_value("jconv_mono.wet_dry", 100.0f);
        machine.set_parameter_value("jconv_mono.gain", 0.0f);
        machine.set_parameter_value("cab.on_off", false);
    }
    machine.set_parameter_value("jconv_mono.on_off", on);
    match_level(machine);
}

void load_impulse(gx_engine::GxMachineBase& machine, const std::string& path) {
    SndfileHandle file(path);
    if (!file || file.frames() < 2) {
        gx_print_warning("studio", "cannot read " + path);
        return;
    }
    const int length = file.frames();
    gain_points ends[] = {{0, 0}, {length - 1, 0}};
    gx_engine::GxJConvSettings settings = impulse_settings(machine);
    settings.setFullIRPath(path);
    settings.setOffset(0);
    settings.setDelay(0);
    settings.setLength(length);
    settings.setGain(unit_energy_gain(file));
    settings.setGainCor(true);
    settings.setGainline(Gainline(ends, 2));
    convolver(machine).set(settings);
    use_impulse(machine, true);
}

std::string capture_name(gx_engine::GxMachineBase& machine) {
    const std::string path = machine.get_parameter_value<std::string>("nam.loadfile");
    return path.empty() || path == "None" ? "" : Glib::path_get_basename(path);
}

bool takes_impulse(const AmpDesign& design) {
    return !uses_tubes(design);
}

bool uses_tubes(const AmpDesign& design) {
    return !design.capture && !design.high_gain && !design.module;
}

void match_level(gx_engine::GxMachineBase& machine) {
    machine.set_parameter_value("cabinettrim.level",
                                (machine.get_parameter_value<bool>("cab.on_off") ?
                                 current_cabinet(machine).trim : 0) +
                                (takes_impulse(current_design(machine)) &&
                                 machine.get_parameter_value<bool>("jconv_mono.on_off") ?
                                 impulse_trim : 0) +
                                channel_trim(machine) +
                                current_design(machine).level +
                                machine.get_parameter_value<float>(studio_output_id));
}

int selected_cabinet(gx_engine::GxMachineBase& machine) {
    if (!machine.get_parameter_value<bool>("cab.on_off")) {
        return -1;
    }
    return &current_cabinet(machine) - cabinet_models;
}

void choose_cabinet(gx_engine::GxMachineBase& machine, int index) {
    if (takes_impulse(current_design(machine)) &&
        machine.get_parameter_value<bool>("jconv_mono.on_off")) {
        use_impulse(machine, false);
    }
    select(machine, "cab.select", cabinet_models[index].id);
    machine.set_parameter_value("cab.on_off", true);
    match_level(machine);
}

std::vector<const char*> power_switches(gx_engine::GxMachineBase& machine) {
    if (current_design(machine).capture) {
        return {"nam.on_off"};
    }
    if (current_design(machine).high_gain) {
        return {"highgain.on_off"};
    }
    if (current_design(machine).module) {
        return {std::string(current_design(machine).module) == "rectifier" ?
                "rectifier.on_off" : "triple.on_off"};
    }
    return {"amp.tonestack.on_off", "con.on_off"};
}

bool is_powered(gx_engine::GxMachineBase& machine) {
    const std::vector<const char*> switches = power_switches(machine);
    return std::all_of(switches.begin(), switches.end(), [&machine](const char *id) {
        return machine.get_parameter_value<bool>(id);
    });
}

void toggle_power(gx_engine::GxMachineBase& machine) {
    const bool on = !is_powered(machine);
    for (const char *id : power_switches(machine)) {
        machine.set_parameter_value(id, on);
    }
}

bool is_bright(gx_engine::GxMachineBase& machine) {
    return machine.get_parameter_value<float>("cab.treble") > 0;
}

void toggle_bright(gx_engine::GxMachineBase& machine) {
    machine.set_parameter_value("cab.treble", is_bright(machine) ? 0.0f : bright_treble);
}

void set_cabinet(gx_engine::GxMachineBase& machine, bool on) {
    if (on && takes_impulse(current_design(machine)) &&
        machine.get_parameter_value<bool>("jconv_mono.on_off")) {
        use_impulse(machine, false);
    }
    machine.set_parameter_value("cab.on_off", on);
    match_level(machine);
}

void apply_gain(gx_engine::GxMachineBase& machine) {
    const AmpDesign& design = current_design(machine);
    const float position = machine.get_parameter_value<float>(studio_gain_id);
    if (design.capture) {
        machine.set_parameter_value("nam.input", design.preamp.at(position));
        return;
    }
    if (design.high_gain) {
        machine.set_parameter_value("highgain.pre", design.preamp.at(position));
        return;
    }
    if (design.module) {
        machine.set_parameter_value(module_id(design, "pre"), design.preamp.at(position));
        return;
    }
    machine.set_parameter_value("amp2.stage1.Pregain", design.preamp.at(position));
    machine.set_parameter_value("gxdistortion.drive", design.drive.at(position));
}

const AmpDesign& current_design(gx_engine::GxMachineBase& machine) {
    return amp_designs.at(machine.get_parameter_value<int>(amp_design_id));
}

std::vector<int> board_pedals(gx_engine::GxMachineBase& machine) {
    std::vector<int> board;
    for (int slot = 0; slot < pedal_kinds; ++slot) {
        const int pedal = machine.get_parameter_value<int>(slot_id(slot)) - 1;
        if (pedal >= 0 && std::find(board.begin(), board.end(), pedal) == board.end()) {
            board.push_back(pedal);
        }
    }
    return board;
}

void arrange_board(gx_engine::GxMachineBase& machine, const std::vector<int>& pedals) {
    for (int slot = 0; slot < pedal_kinds; ++slot) {
        machine.set_parameter_value(
            slot_id(slot), slot < static_cast<int>(pedals.size()) ? pedals[slot] + 1 : 0);
    }
    for (int i = 0; i < pedal_kinds; ++i) {
        if (std::find(pedals.begin(), pedals.end(), i) == pedals.end()) {
            machine.set_parameter_value(std::string(pedal_units[i].unit) + ".on_off", false);
        }
    }
}

void apply_design(gx_engine::GxMachineBase& machine, int index) {
    const AmpDesign& design = amp_designs.at(index);
    switch_off_effects(machine);
    for (const auto& setting : clean_slate) {
        machine.set_parameter_value(setting.first, setting.second);
    }
    place_pedals(machine);
    machine.set_parameter_value("ts9sim.drive", design.overdrive.drive);
    machine.set_parameter_value("ts9sim.on_off", design.overdrive.on && on_board(machine, 0));
    machine.set_parameter_value("gx_distortion.drive", design.distortion.drive);
    machine.set_parameter_value("gx_distortion.on_off",
                                design.distortion.on && on_board(machine, 1));
    // only the drives are part of an amp
    for (int i = 2; i < pedal_kinds; ++i) {
        machine.set_parameter_value(std::string(pedal_units[i].unit) + ".on_off", false);
    }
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
    const bool tube_amp = uses_tubes(design);
    machine.set_parameter_value("amp.tonestack.on_off", tube_amp);
    machine.set_parameter_value("con.on_off", tube_amp);
    if (design.capture) {
        select(machine, "nam.pp", "pre");
        machine.set_parameter_value("nam.position", 20);
        machine.set_parameter_value("nam.output", 0.0f);
        machine.set_parameter_value("nam.on_off", true);
    }
    if (design.module) {
        select_module(machine, design);
    }
    if (design.high_gain) {
        select_high_gain(machine, design);
    }
    machine.set_parameter_value("cab.on_off", true);
    machine.set_parameter_value("noise_gate.on_off", design.noise_gate);
    machine.set_parameter_value(amp_design_id, index);
    apply_gain(machine);
    const std::string cabinet = own_cabinet(design);
    if (!cabinet.empty()) {
        // the choice of the other amps between impulse and cabinet stays
        const bool chosen = machine.get_parameter_value<bool>(impulse_id);
        load_impulse(machine, cabinet);
        machine.set_parameter_value(impulse_id, chosen);
    } else if (takes_impulse(design)) {
        use_impulse(machine, machine.get_parameter_value<bool>(impulse_id));
    }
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

AmpFollower::AmpFollower(gx_engine::GxMachineBase& machine_): machine(machine_) {
    for (int i = 0; i < pedal_kinds; ++i) {
        machine.signal_parameter_value<int>(slot_id(i)).connect(
            sigc::hide(sigc::bind(sigc::ptr_fun(place_pedals), sigc::ref(machine))));
        machine.signal_parameter_value<bool>(std::string(pedal_units[i].unit) + ".on_off").connect(
            sigc::hide(sigc::bind(sigc::ptr_fun(place_pedals), sigc::ref(machine))));
    }
    place_pedals(machine);
    machine.signal_parameter_value<float>(studio_gain_id).connect(
        sigc::hide(sigc::mem_fun(*this, &AmpFollower::follow_gain)));
    machine.signal_parameter_value<float>(studio_output_id).connect(
        sigc::hide(sigc::mem_fun(*this, &AmpFollower::follow_level)));
    machine.signal_parameter_value<bool>("cab.on_off").connect(
        sigc::hide(sigc::mem_fun(*this, &AmpFollower::follow_level)));
    for (const char *id : {amp_design_id, "cab.select", "highgain.voicing", "highgain.channel",
                           "rectifier.mode", "triple.mode"}) {
        machine.signal_parameter_value<int>(id).connect(
            sigc::hide(sigc::mem_fun(*this, &AmpFollower::follow_level)));
    }
    follow_level();
}

void AmpFollower::follow_gain() {
    apply_gain(machine);
}

void AmpFollower::follow_level() {
    match_level(machine);
}

} // namespace gx_studio
