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

#include "gx_knob_panel.h"

namespace gx_studio {

namespace {

const double artwork_scale = 0.5;
const double lamp_x = 875;
const double lamp_y = 272;
const double lamp_radius = 20;
const char *const power_switches[] = {"amp.tonestack.on_off", "con.on_off"};
const Color silkscreen = {0.91, 0.89, 0.85};

const KnobSpec head_knobs[] = {
    {"GAIN",     "amp2.stage1.Pregain",  nullptr,                -6.0},
    {"DRIVE",    "gxdistortion.drive",   nullptr,                0.35},
    {"BASS",     "amp.tonestack.Bass",   "amp.tonestack.on_off", 0.5},
    {"MIDDLE",   "amp.tonestack.Middle", "amp.tonestack.on_off", 0.5},
    {"TREBLE",   "amp.tonestack.Treble", "amp.tonestack.on_off", 0.5},
    {"PRESENCE", "con.Level",            "con.on_off",           1.0},
    {"MASTER",   "amp2.stage2.gain1",    nullptr,                -6.0},
};

} // namespace

KnobPanel::KnobPanel(gx_engine::GxMachineBase& machine_, const Color& ink_)
    : machine(machine_), ink(ink_), knob_frames(load_art(machine_, "studio_knob.png")),
      canvas_width(1), canvas_height(1), scale(1), offset_x(0), offset_y(0) {
    add_events(Gdk::BUTTON_PRESS_MASK | Gdk::BUTTON_RELEASE_MASK |
               Gdk::BUTTON1_MOTION_MASK | Gdk::SCROLL_MASK);
}

ParameterKnob& KnobPanel::add_knob(const KnobSpec& spec, double x, double y, double radius) {
    knobs.push_back(std::make_unique<ParameterKnob>(machine, spec, knob_frames, ink));
    ParameterKnob& knob = *knobs.back();
    knob.place(x, y, radius);
    knob.signal_changed().connect(sigc::mem_fun(*this, &KnobPanel::refresh));
    return knob;
}

void KnobPanel::set_canvas(double width, double height) {
    canvas_width = width;
    canvas_height = height;
}

void KnobPanel::refresh() {
    queue_draw();
}

void KnobPanel::set_ink(const Color& color) {
    ink = color;
    for (auto& knob : knobs) {
        knob->set_ink(color);
    }
}

void KnobPanel::to_canvas(double& x, double& y) const {
    x = (x - offset_x) / scale;
    y = (y - offset_y) / scale;
}

ParameterKnob *KnobPanel::knob_at(double x, double y) {
    to_canvas(x, y);
    for (auto& knob : knobs) {
        if (knob->contains(x, y)) {
            return knob.get();
        }
    }
    return nullptr;
}

bool KnobPanel::on_draw(const Cairo::RefPtr<Cairo::Context>& cr) {
    const double width = get_allocated_width();
    const double height = get_allocated_height();
    scale = std::min(width / canvas_width, height / canvas_height);
    offset_x = (width - canvas_width * scale) / 2;
    offset_y = (height - canvas_height * scale) / 2;
    cr->translate(offset_x, offset_y);
    cr->scale(scale, scale);

    draw_background(cr);
    for (auto& knob : knobs) {
        knob->draw(cr, drag.is_dragging(*knob));
    }
    return true;
}

bool KnobPanel::on_button_press_event(GdkEventButton *event) {
    if (event->button != 1) {
        return false;
    }
    if (ParameterKnob *knob = knob_at(event->x, event->y)) {
        drag.press(*knob, *event);
        refresh();
        return true;
    }
    if (event->type != GDK_BUTTON_PRESS) {
        return false;
    }
    double x = event->x;
    double y = event->y;
    to_canvas(x, y);
    for (auto& knob : knobs) {
        if (knob->label_contains(x, y)) {
            knob->toggle_module();
            return true;
        }
    }
    return on_canvas_click(x, y);
}

bool KnobPanel::on_button_release_event(GdkEventButton *) {
    drag.release();
    refresh();
    return true;
}

bool KnobPanel::on_motion_notify_event(GdkEventMotion *event) {
    return drag.motion(*event);
}

bool KnobPanel::on_scroll_event(GdkEventScroll *event) {
    ParameterKnob *knob = knob_at(event->x, event->y);
    return knob && KnobDrag::scroll(*knob, *event);
}

TopKnob::TopKnob(gx_engine::GxMachineBase& machine_, const KnobSpec& spec)
    : KnobPanel(machine_, silkscreen) {
    set_canvas(80, 76);
    set_size_request(80, 76);
    add_knob(spec, 40, 30, 20);
}

AmpStack::AmpStack(gx_engine::GxMachineBase& machine_)
    : KnobPanel(machine_, current_design(machine_).ink), gain_knob(nullptr) {
    set_canvas(1000, 780);
    set_size_request(640, 500);
    double x = 205;
    for (const KnobSpec& spec : head_knobs) {
        ParameterKnob& knob = add_knob(spec, x, 274, 27);
        if (!gain_knob) {
            gain_knob = &knob;
        }
        x += 95;
    }
    machine.signal_parameter_value<int>("tube.select").connect(
        sigc::hide(sigc::mem_fun(*this, &AmpStack::show_gain_availability)));
    show_gain_availability();
    machine.signal_parameter_value<int>(amp_design_id).connect(
        sigc::hide(sigc::mem_fun(*this, &AmpStack::show_design)));
    show_design();
    for (const char *id : {"cab.select", cabinet_color_id}) {
        machine.signal_parameter_value<int>(id).connect(
            sigc::hide(sigc::mem_fun(*this, &AmpStack::show_cabinet)));
    }
    show_cabinet();
    for (const char *id : power_switches) {
        machine.signal_parameter_value<bool>(id).connect(
            sigc::hide(sigc::mem_fun(*this, &AmpStack::refresh)));
    }
}

void AmpStack::show_design() {
    const AmpDesign& design = current_design(machine);
    head = load_art(machine, head_artwork(design));
    set_ink(design.ink);
    refresh();
}

void AmpStack::show_cabinet() {
    front = load_art(machine, front_artwork(machine));
    speakers = load_art(machine, speaker_artwork(machine));
    match_cabinet_level(machine);
    refresh();
}

void AmpStack::show_gain_availability() {
    const int no_amp = machine.get_parameter("tube.select").getUpperAsFloat();
    gain_knob->set_available(machine.get_parameter_value<int>("tube.select") != no_amp);
}

bool AmpStack::is_powered() const {
    return std::all_of(std::begin(power_switches), std::end(power_switches),
                       [this](const char *id) { return machine.get_parameter_value<bool>(id); });
}

void AmpStack::toggle_power() {
    const bool on = !is_powered();
    for (const char *id : power_switches) {
        machine.set_parameter_value(id, on);
    }
}

bool AmpStack::on_canvas_click(double x, double y) {
    if (std::hypot(x - lamp_x, y - lamp_y) > lamp_radius) {
        return false;
    }
    toggle_power();
    return true;
}

void AmpStack::draw_background(const Cairo::RefPtr<Cairo::Context>& cr) {
    cr->save();
    cr->scale(artwork_scale, artwork_scale);
    for (const auto& layer : {speakers, front, head}) {
        cr->set_source(layer, 0, 0);
        cr->paint();
    }
    cr->restore();

    if (is_powered()) {
        draw_lamp(cr);
    }
    const Color& ink = current_design(machine).ink;
    cr->set_source_rgb(ink.red, ink.green, ink.blue);
    centered_text(cr, "POWER", lamp_x, 323, 11);
}

void AmpStack::draw_lamp(const Cairo::RefPtr<Cairo::Context>& cr) const {
    const Color& color = current_design(machine).lamp;
    auto glow = Cairo::RadialGradient::create(lamp_x, lamp_y, 2, lamp_x, lamp_y, 30);
    glow->add_color_stop_rgba(0, 1.0, 0.85, 0.7, 1.0);
    glow->add_color_stop_rgba(0.3, color.red, color.green, color.blue, 0.95);
    glow->add_color_stop_rgba(1, color.red, color.green, color.blue, 0.0);
    cr->set_source(glow);
    cr->arc(lamp_x, lamp_y, 30, 0, 2 * M_PI);
    cr->fill();
}

} // namespace gx_studio
