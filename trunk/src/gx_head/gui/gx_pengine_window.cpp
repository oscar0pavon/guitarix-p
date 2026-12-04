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
    float default_value;
};

const Binding bindings[GX_KNOB_COUNT] = {
    {"ui.studio_gain",       0.5},
    {"amp.tonestack.Bass",   0.5},
    {"amp.tonestack.Middle", 0.5},
    {"amp.tonestack.Treble", 0.5},
    {"amp2.stage2.gain1",    -6.0},
    {"con.Level",            1.0},
    {"cab.bass",             0.0},
};

const float no_turn = -1;

} // namespace

PengineWindow::PengineWindow(gx_engine::GxMachineBase& machine_)
    : machine(machine_) {
    requested.connect(sigc::mem_fun(*this, &PengineWindow::apply_requests));
    for (int i = 0; i < GX_KNOB_COUNT; ++i) {
        const GxKnobName knob = static_cast<GxKnobName>(i);
        turns[i] = no_turn;
        resets[i] = false;
        machine.signal_parameter_value<float>(bindings[i].id).connect(
            sigc::hide(sigc::bind(sigc::mem_fun(*this, &PengineWindow::show), knob)));
        show(knob);
    }
    // quitting ends in _exit(), which skips destructors
    GxExit::get_instance().signal_exit().connect(
        sigc::hide(sigc::mem_fun(*this, &PengineWindow::close)));

    const std::string art = machine.get_options().get_builder_filepath("");
    const GxWindowHost host = {this, &PengineWindow::turn, &PengineWindow::reset};
    thread = std::thread([art, host] { gx_window_run(art.c_str(), host); });
}

PengineWindow::~PengineWindow() {
    close();
}

void PengineWindow::close() {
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

void PengineWindow::apply_requests() {
    for (int i = 0; i < GX_KNOB_COUNT; ++i) {
        const GxKnobName knob = static_cast<GxKnobName>(i);
        const float position = turns[i].exchange(no_turn);
        if (position != no_turn) {
            set_position(knob, position);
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
    }
}

void PengineWindow::show(GxKnobName knob) {
    const gx_engine::Parameter& p = machine.get_parameter(bindings[knob].id);
    const float lower = p.getLowerAsFloat();
    gx_window_show_knob(knob, (machine.get_parameter_value<float>(bindings[knob].id) - lower)
                              / (p.getUpperAsFloat() - lower));
}
