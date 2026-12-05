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

#include "gx_pengine_window.h"
#include "gx_amp_design.h"

namespace {

struct Binding {
    const char *id;
    const char *switch_id;
    float default_value;
};

const Binding bindings[GX_KNOB_COUNT] = {
    {"ui.studio_gain",       nullptr,                0.5},
    {"amp.tonestack.Bass",   "amp.tonestack.on_off", 0.5},
    {"amp.tonestack.Middle", "amp.tonestack.on_off", 0.5},
    {"amp.tonestack.Treble", "amp.tonestack.on_off", 0.5},
    {"amp2.stage2.gain1",    nullptr,                -6.0},
    {"con.Level",            "con.on_off",           1.0},
    {"cab.bass",             nullptr,                0.0},
    {"ui.studio_output",     nullptr,                0.0},
    {"highgain.low",         nullptr,                0.5},
    {"highgain.mid",         nullptr,                0.5},
    {"highgain.high",        nullptr,                0.9},
    {"highgain.post",        nullptr,                0.3},
    {"highgain.resonance",   nullptr,                0.5},
    {"highgain.presence",    nullptr,                0.9},
    {"rectifier.bass",       nullptr,                0.9},
    {"rectifier.mid",        nullptr,                0.6},
    {"rectifier.treble",     nullptr,                0.8},
    {"rectifier.master",     nullptr,                0.3},
    {"rectifier.presence",   nullptr,                0.3},
    {"triple.bass",          nullptr,                0.6},
    {"triple.mid",           nullptr,                0.5},
    {"triple.treble",        nullptr,                0.6},
    {"triple.master",        nullptr,                0.5},
    {"triple.presence",      nullptr,                0.5},
    {"triple.resonance",     nullptr,                0.5},
    {"ts9sim.drive",            "ts9sim.on_off",        0.35},
    {"ts9sim.level",            "ts9sim.on_off",        -6.0},
    {"ts9sim.tone",             "ts9sim.on_off",        400},
    {"gx_distortion.drive",     "gx_distortion.on_off", 0.6},
    {"gx_distortion.gain",      "gx_distortion.on_off", 2.0},
    {"gx_distortion.high_gain", "gx_distortion.on_off", 10},
    {"dide.bpm",                "dide.on_off",          120},
    {"dide.feedback",           "dide.on_off",          30},
    {"dide.gain",               "dide.on_off",          40},
    {"freeverb.RoomSize",       "freeverb.on_off",      0.5},
    {"freeverb.wet_dry",        "freeverb.on_off",      25},
    {"freeverb.damp",           "freeverb.on_off",      0.5},
    {"compressor.threshold",    "compressor.on_off",    -30},
    {"compressor.ratio",        "compressor.on_off",    3},
    {"compressor.attack",       "compressor.on_off",    0.01},
    {"lpbboost.Boost",          "lpbboost.on_off",      0.5},
    {"chorus_mono.level",       "chorus_mono.on_off",   0.5},
    {"chorus_mono.freq",        "chorus_mono.on_off",   2},
    {"chorus_mono.wet_dry",     "chorus_mono.on_off",   50},
    {"tremolo.freq",            "tremolo.on_off",       5},
    {"tremolo.depth",           "tremolo.on_off",       0.5},
    {"tremolo.wet_dry",         "tremolo.on_off",       100},
    {"gain.gain",            "gain.on_off",          0.0},
    {"noise_gate.threshold", "noise_gate.on_off",    0.017},
    {"amp.out_master",       nullptr,                0.0},
};

const float no_turn = -1;

enum Option { OPTION_TUBES, OPTION_VOICING, OPTION_MODE, OPTION_CABINET, OPTION_COLOR,
              OPTION_CAPTURE, OPTION_IMPULSE_FILE, OPTION_IMPULSE,
              OPTION_COVERING, OPTION_CLOTH, OPTION_RECTIFIER, OPTION_SUPPLY };

// highgain.channel counts Clean and Crunch from 1
const int first_mode = 1;
const char *const cab_color_id = "ui.rig_cab_color";
const char *const cab_covering_id = "ui.rig_cab_covering";
const char *const cab_cloth_id = "ui.rig_cab_cloth";
// the order of these three follows gx_cab_materials.c
const char *const cab_covering_names[GX_CAB_COVERINGS] = {
    "Original", "Tolex", "Croc leather", "Tweed", "Smooth vinyl",
};
const char *const cab_cloth_names[GX_CAB_CLOTHS] = {
    "Original", "Black", "Tan", "Salt and pepper", "Oxblood",
};
const char *const cab_color_names[GX_CAB_COLORS] = {
    "Original", "Black", "White", "Red", "Blue", "Green", "Orange",
};
const int warning_milliseconds = 500;
// NAM loads a few milliseconds after it is asked to
const int capture_check_milliseconds = 200;

bool has_impulse(gx_engine::GxMachineBase& machine) {
    const std::string file = gx_studio::impulse_settings(machine).getIRFile();
    return !file.empty() &&
        Glib::file_test(gx_studio::impulse_settings(machine).getFullIRPath(),
                        Glib::FILE_TEST_EXISTS);
}

bool uses_impulse(gx_engine::GxMachineBase& machine) {
    return gx_studio::takes_impulse(gx_studio::current_design(machine)) &&
        machine.get_parameter_value<bool>("jconv_mono.on_off");
}

bool has_suffix(const std::string& name, const std::string& suffix) {
    return name.size() > suffix.size() &&
        Glib::ustring(name.substr(name.size() - suffix.size())).lowercase() == suffix;
}

int choices(gx_engine::GxMachineBase& machine, const char *id) {
    return machine.get_parameter(id).getUpperAsFloat() + 1;
}

std::string choice_label(gx_engine::GxMachineBase& machine, const char *id) {
    const value_pair *names = machine.get_parameter(id).getValueNames();
    return gx_engine::Parameter::value_label(names[machine.get_parameter_value<int>(id)]);
}

void step_choice(gx_engine::GxMachineBase& machine, const char *id, int step,
                 int count, int first = 0) {
    const int index = machine.get_parameter_value<int>(id) - first;
    machine.set_parameter_value(id, first + (index + step + count) % count);
}

// as gx_level_meter.cpp
const char *const meter_ids[GX_METERS] = {"inputmeter.level", "maxlevel.left"};
const float floor_db = -60;
const float fall_db = 1.5;
const float warning_db = -12;
const int clip_updates = 25;
const int no_amp = -1;
const int no_cab = -1;

} // namespace

PengineWindow::PengineWindow(gx_engine::GxMachineBase& machine_)
    : machine(machine_), rigs(machine_) {
    selected = no_amp;
    selected_cab = no_cab;
    browsing = OPTION_CAPTURE;
    requested.connect(sigc::mem_fun(*this, &PengineWindow::apply_requests));
    for (int i = 0; i < GX_KNOB_COUNT; ++i) {
        const GxKnobName knob = static_cast<GxKnobName>(i);
        turns[i] = no_turn;
        resets[i] = false;
        toggles[i] = false;
        machine.signal_parameter_value<float>(bindings[i].id).connect(
            sigc::hide(sigc::bind(sigc::mem_fun(*this, &PengineWindow::show), knob)));
        show(knob);
    }
    for (const char *id : {"amp.tonestack.on_off", "con.on_off", "gain.on_off", "noise_gate.on_off",
                           "ts9sim.on_off", "gx_distortion.on_off",
                           "dide.on_off", "freeverb.on_off",
                           "compressor.on_off", "lpbboost.on_off", "chorus_mono.on_off",
                           "tremolo.on_off"}) {
        machine.signal_parameter_value<bool>(id).connect(
            sigc::hide(sigc::mem_fun(*this, &PengineWindow::enable_knobs)));
    }
    for (const char *id : {"tube.select", gx_studio::amp_design_id}) {
        machine.signal_parameter_value<int>(id).connect(
            sigc::hide(sigc::mem_fun(*this, &PengineWindow::enable_knobs)));
    }
    enable_knobs();
    machine.signal_parameter_value<int>(gx_studio::amp_design_id).connect(
        sigc::hide(sigc::mem_fun(*this, &PengineWindow::show_amp)));
    show_amp();
    machine.signal_parameter_value<int>("cab.select").connect(
        sigc::hide(sigc::mem_fun(*this, &PengineWindow::show_cab)));
    machine.signal_parameter_value<bool>("cab.on_off").connect(
        sigc::hide(sigc::mem_fun(*this, &PengineWindow::show_cab)));
    machine.signal_parameter_value<bool>("jconv_mono.on_off").connect(
        sigc::hide(sigc::mem_fun(*this, &PengineWindow::show_cab)));
    machine.signal_parameter_value<int>(gx_studio::amp_design_id).connect(
        sigc::hide(sigc::mem_fun(*this, &PengineWindow::show_cab)));
    show_cab();
    rigs.signal_changed().connect(sigc::mem_fun(*this, &PengineWindow::show_rigs));
    show_rigs();
    mute_requested = false;
    for (int i = 0; i < GX_METERS; ++i) {
        meter_db[i] = floor_db;
        clip_hold[i] = 0;
        machine.signal_parameter_value<float>(meter_ids[i]).connect(sigc::bind(
            sigc::mem_fun(*this, &PengineWindow::show_meter), static_cast<GxMeter>(i)));
        machine.set_update_parameter(this, meter_ids[i], true);
    }
    machine.signal_state_change().connect(
        sigc::hide(sigc::mem_fun(*this, &PengineWindow::show_state)));
    show_state();
    for (std::atomic<int>& step : option_steps) {
        step = 0;
    }
    power_requested = false;
    bright_requested = false;
    const auto options = sigc::hide_return(sigc::mem_fun(*this, &PengineWindow::show_options));
    for (const char *id : {"tube.select", "highgain.voicing", "highgain.channel",
                           "rectifier.mode", "rectifier.diodes", "rectifier.supply", "triple.mode",
                           gx_studio::amp_design_id}) {
        machine.signal_parameter_value<int>(id).connect(sigc::hide(options));
    }
    machine.signal_parameter_value<bool>("cab.on_off").connect(sigc::hide(options));
    const auto finish = [this]() {
        gx_window_show_cab_finish(machine.get_parameter_value<int>(cab_color_id),
                                  machine.get_parameter_value<int>(cab_covering_id),
                                  machine.get_parameter_value<int>(cab_cloth_id));
    };
    for (const char *id : {cab_color_id, cab_covering_id, cab_cloth_id}) {
        machine.signal_parameter_value<int>(id).connect(sigc::hide(options));
        machine.signal_parameter_value<int>(id).connect(sigc::hide(sigc::slot<void>(finish)));
    }
    finish();
    for (int slot = 1; slot <= GX_PEDALS; ++slot) {
        machine.signal_parameter_value<int>("ui.rig_pedal_" + std::to_string(slot)).connect(
            sigc::hide(sigc::mem_fun(*this, &PengineWindow::show_board)));
    }
    show_board();
    // other modules in the chain have no signal of their own to follow
    Glib::signal_timeout().connect(
        sigc::mem_fun(*this, &PengineWindow::show_options), warning_milliseconds);
    show_options();
    const auto switches = sigc::mem_fun(*this, &PengineWindow::show_switches);
    for (const char *id : {"amp.tonestack.on_off", "con.on_off", "nam.on_off", "highgain.on_off",
                           "rectifier.on_off", "triple.on_off"}) {
        machine.signal_parameter_value<bool>(id).connect(sigc::hide(switches));
    }
    machine.signal_parameter_value<float>("cab.treble").connect(sigc::hide(switches));
    machine.signal_parameter_value<int>(gx_studio::amp_design_id).connect(sigc::hide(switches));
    show_switches();
    // quitting ends in _exit(), which skips destructors
    GxExit::get_instance().signal_exit().connect(
        sigc::hide(sigc::mem_fun(*this, &PengineWindow::close)));

    const std::string art = machine.get_options().get_builder_filepath("");
    const GxWindowHost host = {this, &PengineWindow::turn, &PengineWindow::reset,
                               &PengineWindow::select,
                               &PengineWindow::select_cab,
                               &PengineWindow::load_rig, &PengineWindow::save_rig,
                               &PengineWindow::toggle, &PengineWindow::mute,
                               &PengineWindow::choose, &PengineWindow::pick,
                               &PengineWindow::power,
                               &PengineWindow::bright,
                               &PengineWindow::arrange};
    closing = false;
    load_failed = false;
    ended.connect(sigc::mem_fun(*this, &PengineWindow::on_ended));
    thread = std::thread([this, art, host] {
        load_failed = !gx_window_run(art.c_str(), host);
        if (!closing) {
            ended.emit();
        }
    });
}

PengineWindow::~PengineWindow() {
    close();
}

void PengineWindow::close() {
    for (const char *id : meter_ids) {
        machine.set_update_parameter(this, id, false);
    }
    if (thread.joinable()) {
        closing = true;
        gx_window_close();
        thread.join();
    }
}

void PengineWindow::on_ended() {
    if (load_failed) {
        failed();
    } else {
        closed();
    }
}

void PengineWindow::turn(void *context, GxKnobName knob, float position) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    window.turns[knob] = position;
    window.requested.emit();
}

void PengineWindow::reset(void *context, GxKnobName knob) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    window.resets[knob] = true;
    window.requested.emit();
}

void PengineWindow::select(void *context, int amp) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    window.selected = amp;
    window.requested.emit();
}

void PengineWindow::select_cab(void *context, int cab) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    window.selected_cab = cab;
    window.requested.emit();
}

void PengineWindow::load_rig(void *context, const char *name) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    {
        std::lock_guard<std::mutex> lock(window.rig_mutex);
        window.rig_to_load = name;
    }
    window.requested.emit();
}

void PengineWindow::save_rig(void *context, const char *name) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    {
        std::lock_guard<std::mutex> lock(window.rig_mutex);
        window.rig_to_save = name;
    }
    window.requested.emit();
}

void PengineWindow::toggle(void *context, GxKnobName knob) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    window.toggles[knob] = true;
    window.requested.emit();
}

void PengineWindow::mute(void *context) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    window.mute_requested = true;
    window.requested.emit();
}

void PengineWindow::choose(void *context, int option, int step) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    window.option_steps[option] += step;
    window.requested.emit();
}

void PengineWindow::pick(void *context, const char *name) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    {
        std::lock_guard<std::mutex> lock(window.rig_mutex);
        window.picked = name;
    }
    window.requested.emit();
}

void PengineWindow::browse(int option, const std::string& start) {
    browsing = option;
    folder = Glib::file_test(start, Glib::FILE_TEST_IS_DIR) ? start : Glib::get_home_dir();
    show_files();
}

void PengineWindow::show_files(const std::string& problem) {
    const std::string suffix = browsing == OPTION_CAPTURE ? ".nam" : ".wav";
    std::vector<std::string> folders, files;
    try {
        for (const std::string& name : Glib::Dir(folder)) {
            if (name[0] == '.') {
                continue;
            }
            if (Glib::file_test(Glib::build_filename(folder, name), Glib::FILE_TEST_IS_DIR)) {
                folders.push_back(name + "/");
            } else if (has_suffix(name, suffix)) {
                files.push_back(name);
            }
        }
    } catch (const Glib::FileError& error) {
        gx_print_warning("window", error.what());
    }
    std::sort(folders.begin(), folders.end());
    std::sort(files.begin(), files.end());
    if (folder != "/") {
        folders.insert(folders.begin(), "..");
    }
    folders.insert(folders.end(), files.begin(), files.end());

    std::vector<const char*> names;
    for (const std::string& name : folders) {
        names.push_back(name.c_str());
    }
    const std::string title = problem.empty() ? folder : problem;
    gx_window_show_files(title.c_str(), names.data(), names.size());
}

void PengineWindow::open_picked(const std::string& name) {
    if (name == "..") {
        folder = Glib::path_get_dirname(folder);
        show_files();
        return;
    }
    if (name.back() == '/') {
        folder = Glib::build_filename(folder, name.substr(0, name.size() - 1));
        show_files();
        return;
    }
    const std::string path = Glib::build_filename(folder, name);
    if (browsing == OPTION_CAPTURE) {
        gx_studio::load_capture(machine, path);
        Glib::signal_timeout().connect_once(
            sigc::bind(sigc::mem_fun(*this, &PengineWindow::check_capture), name, path),
            capture_check_milliseconds);
    } else {
        gx_studio::load_impulse(machine, path);
        finish_picked(name, gx_studio::impulse_settings(machine).getFullIRPath() == path);
    }
}

void PengineWindow::check_capture(const std::string& name, const std::string& path) {
    finish_picked(name, machine.get_parameter_value<std::string>("nam.loadfile") == path);
}

void PengineWindow::finish_picked(const std::string& name, bool loaded) {
    if (loaded) {
        gx_window_show_files(nullptr, nullptr, 0);
        show_options();
        show_cab();
    } else {
        show_files("Cannot load " + name);
    }
}

void PengineWindow::arrange(void *context, const int *pedals, int count) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    {
        std::lock_guard<std::mutex> lock(window.rig_mutex);
        window.board.assign(pedals, pedals + count);
        window.rearranged = true;
    }
    window.requested.emit();
}

void PengineWindow::show_board() {
    const std::vector<int> pedals = gx_studio::board_pedals(machine);
    gx_window_show_board(pedals.data(), pedals.size());
}

void PengineWindow::power(void *context) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    window.power_requested = true;
    window.requested.emit();
}

void PengineWindow::bright(void *context) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    window.bright_requested = true;
    window.requested.emit();
}

void PengineWindow::apply_option(int option, int step) {
    switch (option) {
    case OPTION_TUBES:
        step_choice(machine, "tube.select", step, choices(machine, "tube.select"));
        break;
    case OPTION_VOICING:
        step_choice(machine, "highgain.voicing", step, 2);
        break;
    case OPTION_MODE:
        if (const char *module = gx_studio::current_design(machine).module) {
            const std::string id = std::string(module) + ".mode";
            step_choice(machine, id.c_str(), step, choices(machine, id.c_str()));
        } else {
            step_choice(machine, "highgain.channel", step, 2, first_mode);
        }
        break;
    case OPTION_RECTIFIER:
        step_choice(machine, "rectifier.diodes", step, 2);
        break;
    case OPTION_SUPPLY:
        step_choice(machine, "rectifier.supply", step, 2);
        break;
    case OPTION_CABINET:
        gx_studio::set_cabinet(machine, !machine.get_parameter_value<bool>("cab.on_off"));
        break;
    case OPTION_CAPTURE:
        browse(option, machine.get_parameter_value<std::string>("nam.loadpath"));
        break;
    case OPTION_IMPULSE_FILE:
        browse(option, has_impulse(machine) ?
               gx_studio::impulse_settings(machine).getIRDir() :
               machine.get_parameter_value<std::string>("nam.loadpath"));
        break;
    case OPTION_IMPULSE:
        gx_studio::use_impulse(machine, !machine.get_parameter_value<bool>("jconv_mono.on_off"));
        break;
    case OPTION_COLOR:
        step_choice(machine, cab_color_id, step, GX_CAB_COLORS);
        break;
    case OPTION_COVERING:
        step_choice(machine, cab_covering_id, step, GX_CAB_COVERINGS);
        break;
    case OPTION_CLOTH:
        step_choice(machine, cab_cloth_id, step, GX_CAB_CLOTHS);
        break;
    }
}

// what the current amp has to choose
bool PengineWindow::show_options() {
    const gx_studio::AmpDesign& design = gx_studio::current_design(machine);
    std::vector<GxOption> options;
    const auto add = [&options](Option id, const std::string& text,
                                GxPanel panel = GX_PANEL_AMP, bool opens = false) {
        GxOption option = {id, panel, opens, ""};
        std::snprintf(option.text, sizeof(option.text), "%s", text.c_str());
        options.push_back(option);
    };
    const bool tubes = gx_studio::uses_tubes(design);
    if (tubes) {
        const int index = machine.get_parameter_value<int>("tube.select");
        const value_pair *names = machine.get_parameter("tube.select").getValueNames();
        add(OPTION_TUBES, index == choices(machine, "tube.select") - 1 ?
            "No amp" : gx_engine::Parameter::value_label(names[index]));
    }
    if (design.high_gain && !design.rhythm) {
        add(OPTION_VOICING, machine.get_parameter_value<int>("highgain.voicing") ?
            "Voicing: Thick" : "Voicing: Tight");
    }
    if (design.rhythm) {
        add(OPTION_MODE, machine.get_parameter_value<int>("highgain.channel") > first_mode ?
            "Mode: Crunch" : "Mode: Clean");
    }
    if (design.module && std::string(design.module) == "rectifier") {
        add(OPTION_MODE, "Mode: " + choice_label(machine, "rectifier.mode"));
        add(OPTION_RECTIFIER, choice_label(machine, "rectifier.diodes"));
        add(OPTION_SUPPLY, "Power: " + choice_label(machine, "rectifier.supply"));
    } else if (design.module) {
        add(OPTION_MODE, "Channel: " + choice_label(machine, "triple.mode"));
    }
    if (design.capture) {
        const std::string capture = gx_studio::capture_name(machine);
        add(OPTION_CAPTURE, capture.empty() ? "Load capture..." : capture, GX_PANEL_AMP, true);
    }
    add(OPTION_CABINET, machine.get_parameter_value<bool>("cab.on_off") ?
        "Cabinet: On" : "Cabinet: Off", GX_PANEL_CAB);
    add(OPTION_COLOR, std::string("Color: ") +
        cab_color_names[machine.get_parameter_value<int>(cab_color_id)], GX_PANEL_CAB);
    add(OPTION_COVERING, std::string("Covering: ") +
        cab_covering_names[machine.get_parameter_value<int>(cab_covering_id)], GX_PANEL_CAB);
    add(OPTION_CLOTH, std::string("Cloth: ") +
        cab_cloth_names[machine.get_parameter_value<int>(cab_cloth_id)], GX_PANEL_CAB);
    if (gx_studio::takes_impulse(design)) {
        add(OPTION_IMPULSE_FILE, has_impulse(machine) ?
            gx_studio::impulse_settings(machine).getIRFile() : "Load impulse...",
            GX_PANEL_CAB, true);
        if (has_impulse(machine)) {
            add(OPTION_IMPULSE, machine.get_parameter_value<bool>("jconv_mono.on_off") ?
                "Impulse: On" : "Impulse: Off", GX_PANEL_CAB);
        }
    }
    const std::string others = tubes ? gx_studio::active_replacements(machine) : "";
    gx_window_show_options(options.data(), options.size(),
                           others.empty() ? "" : ("Also in the chain: " + others).c_str());
    return true;
}

void PengineWindow::show_switches() {
    gx_window_show_switches(
        gx_studio::is_powered(machine),
        gx_studio::current_design(machine).full_controls ? -1 : gx_studio::is_bright(machine));
}

void PengineWindow::show_meter(float amplitude, GxMeter meter) {
    const float db = 20 * std::log10(std::max(amplitude, 1e-6f));
    meter_db[meter] = std::clamp(std::max(db, meter_db[meter] - fall_db), floor_db, 0.0f);
    clip_hold[meter] = amplitude >= 1.0 ? clip_updates : std::max(clip_hold[meter] - 1, 0);
    gx_window_show_meter(meter, 1 - meter_db[meter] / floor_db,
                         clip_hold[meter] ? GX_LEVEL_CLIPPED :
                         meter_db[meter] > warning_db ? GX_LEVEL_HIGH : GX_LEVEL_NORMAL);
}

void PengineWindow::show_state() {
    gx_window_show_mute(machine.get_state() == gx_engine::kEngineOff);
}

void PengineWindow::show_rigs() {
    const std::vector<Glib::ustring> names = rigs.names();
    std::vector<const char*> pointers;
    for (const Glib::ustring& name : names) {
        pointers.push_back(name.c_str());
    }
    const auto current = std::find(names.begin(), names.end(), rigs.current());
    gx_window_show_rigs(pointers.data(), pointers.size(),
                        current == names.end() ? -1 : current - names.begin());
}

void PengineWindow::apply_requests() {
    for (int i = 0; i < GX_OPTIONS_MAX; ++i) {
        if (const int step = option_steps[i].exchange(0)) {
            apply_option(i, step);
        }
    }
    if (power_requested.exchange(false)) {
        gx_studio::toggle_power(machine);
    }
    if (bright_requested.exchange(false)) {
        gx_studio::toggle_bright(machine);
    }
    if (mute_requested.exchange(false)) {
        machine.set_state(machine.get_state() == gx_engine::kEngineOff ?
                          gx_engine::kEngineOn : gx_engine::kEngineOff);
    }
    std::string load, save, file;
    {
        std::lock_guard<std::mutex> lock(rig_mutex);
        load.swap(rig_to_load);
        save.swap(rig_to_save);
        file.swap(picked);
    }
    std::vector<int> pedals;
    bool arranging;
    {
        std::lock_guard<std::mutex> lock(rig_mutex);
        pedals = board;
        arranging = rearranged;
        rearranged = false;
    }
    if (arranging) {
        gx_studio::arrange_board(machine, pedals);
        show_board();
    }
    if (!file.empty()) {
        open_picked(file);
    }
    if (!load.empty()) {
        rigs.load(load);
    }
    if (!save.empty()) {
        rigs.save(save);
    }
    const int amp = selected.exchange(no_amp);
    if (amp != no_amp && amp != machine.get_parameter_value<int>(gx_studio::amp_design_id)) {
        gx_studio::apply_design(machine, amp);
    }
    const int cab = selected_cab.exchange(no_cab);
    if (cab != no_cab) {
        gx_studio::choose_cabinet(machine, cab);
    }
    for (int i = 0; i < GX_KNOB_COUNT; ++i) {
        const GxKnobName knob = static_cast<GxKnobName>(i);
        const float position = turns[i].exchange(no_turn);
        if (position != no_turn) {
            set_position(knob, position);
        }
        if (toggles[i].exchange(false) && bindings[i].switch_id) {
            const char *id = bindings[i].switch_id;
            machine.set_parameter_value(id, !machine.get_parameter_value<bool>(id));
        }
        if (resets[i].exchange(false)) {
            set_value(knob, bindings[i].default_value);
        }
    }
}

void PengineWindow::set_position(GxKnobName knob, float position) {
    const gx_engine::Parameter& p = machine.get_parameter(bindings[knob].id);
    const float lower = p.getLowerAsFloat();
    const float upper = p.getUpperAsFloat();
    const float step = p.getStepAsFloat();
    const float value = lower + position * (upper - lower);
    set_value(knob, std::clamp(std::round(value / step) * step, lower, upper));
}

void PengineWindow::set_value(GxKnobName knob, float value) {
    machine.set_parameter_value(bindings[knob].id, value);
    if (knob == GX_KNOB_GAIN) {
        gx_studio::apply_gain(machine);
    } else if (knob == GX_KNOB_OUTPUT) {
        gx_studio::match_level(machine);
    }
}

void PengineWindow::show(GxKnobName knob) {
    const gx_engine::Parameter& p = machine.get_parameter(bindings[knob].id);
    const float lower = p.getLowerAsFloat();
    const float value = machine.get_parameter_value<float>(bindings[knob].id);
    gx_window_show_knob(knob, (value - lower) / (p.getUpperAsFloat() - lower), value);
}

// Gain needs a tube model, NAM or the High Gain amp
bool PengineWindow::is_enabled(GxKnobName knob) const {
    if (knob == GX_KNOB_GAIN) {
        const gx_studio::AmpDesign& design = gx_studio::current_design(machine);
        const int no_tubes = machine.get_parameter("tube.select").getUpperAsFloat();
        return !gx_studio::uses_tubes(design) ||
            machine.get_parameter_value<int>("tube.select") != no_tubes;
    }
    const char *switch_id = bindings[knob].switch_id;
    return !switch_id || machine.get_parameter_value<bool>(switch_id);
}

void PengineWindow::show_amp() {
    gx_window_show_amp(machine.get_parameter_value<int>(gx_studio::amp_design_id));
}

void PengineWindow::show_cab() {
    gx_window_show_cab(uses_impulse(machine) ?
                       GX_CAB_COUNT : gx_studio::selected_cabinet(machine));
}

void PengineWindow::enable_knobs() {
    for (int i = 0; i < GX_KNOB_COUNT; ++i) {
        const GxKnobName knob = static_cast<GxKnobName>(i);
        gx_window_enable_knob(knob, is_enabled(knob));
    }
}
