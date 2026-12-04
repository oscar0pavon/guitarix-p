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
    {"gain.gain",            "gain.on_off",          0.0},
    {"noise_gate.threshold", "noise_gate.on_off",    0.017},
    {"amp.out_master",       nullptr,                0.0},
};

const float no_turn = -1;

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
    : machine(machine_), gigs(machine_) {
    selected = no_amp;
    selected_cab = no_cab;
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
    for (const char *id : {"amp.tonestack.on_off", "con.on_off", "gain.on_off", "noise_gate.on_off"}) {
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
    show_cab();
    gigs.signal_changed().connect(sigc::mem_fun(*this, &PengineWindow::show_gigs));
    show_gigs();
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
    // quitting ends in _exit(), which skips destructors
    GxExit::get_instance().signal_exit().connect(
        sigc::hide(sigc::mem_fun(*this, &PengineWindow::close)));

    const std::string art = machine.get_options().get_builder_filepath("");
    const GxWindowHost host = {this, &PengineWindow::turn, &PengineWindow::reset,
                               &PengineWindow::select,
                               &PengineWindow::select_cab,
                               &PengineWindow::load_gig, &PengineWindow::save_gig,
                               &PengineWindow::toggle, &PengineWindow::mute};
    thread = std::thread([art, host] { gx_window_run(art.c_str(), host); });
}

PengineWindow::~PengineWindow() {
    close();
}

void PengineWindow::close() {
    for (const char *id : meter_ids) {
        machine.set_update_parameter(this, id, false);
    }
    if (thread.joinable()) {
        gx_window_close();
        thread.join();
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

void PengineWindow::load_gig(void *context, const char *name) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    {
        std::lock_guard<std::mutex> lock(window.gig_mutex);
        window.gig_to_load = name;
    }
    window.requested.emit();
}

void PengineWindow::save_gig(void *context, const char *name) {
    PengineWindow& window = *static_cast<PengineWindow*>(context);
    {
        std::lock_guard<std::mutex> lock(window.gig_mutex);
        window.gig_to_save = name;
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

void PengineWindow::show_gigs() {
    const std::vector<Glib::ustring> names = gigs.names();
    std::vector<const char*> pointers;
    for (const Glib::ustring& name : names) {
        pointers.push_back(name.c_str());
    }
    const auto current = std::find(names.begin(), names.end(), gigs.current());
    gx_window_show_gigs(pointers.data(), pointers.size(),
                        current == names.end() ? -1 : current - names.begin());
}

void PengineWindow::apply_requests() {
    if (mute_requested.exchange(false)) {
        machine.set_state(machine.get_state() == gx_engine::kEngineOff ?
                          gx_engine::kEngineOn : gx_engine::kEngineOff);
    }
    std::string load, save;
    {
        std::lock_guard<std::mutex> lock(gig_mutex);
        load.swap(gig_to_load);
        save.swap(gig_to_save);
    }
    if (!load.empty()) {
        gigs.load(load);
    }
    if (!save.empty()) {
        gigs.save(save);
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

// as in the studio window: Gain needs a tube model, NAM or the High Gain amp
bool PengineWindow::is_enabled(GxKnobName knob) const {
    if (knob == GX_KNOB_GAIN) {
        const gx_studio::AmpDesign& design = gx_studio::current_design(machine);
        const int no_tubes = machine.get_parameter("tube.select").getUpperAsFloat();
        return design.capture || design.high_gain ||
            machine.get_parameter_value<int>("tube.select") != no_tubes;
    }
    const char *switch_id = bindings[knob].switch_id;
    return !switch_id || machine.get_parameter_value<bool>(switch_id);
}

void PengineWindow::show_amp() {
    gx_window_show_amp(machine.get_parameter_value<int>(gx_studio::amp_design_id));
}

void PengineWindow::show_cab() {
    gx_window_show_cab(gx_studio::selected_cabinet(machine));
}

void PengineWindow::enable_knobs() {
    for (int i = 0; i < GX_KNOB_COUNT; ++i) {
        const GxKnobName knob = static_cast<GxKnobName>(i);
        gx_window_enable_knob(knob, is_enabled(knob));
    }
}
