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
const double control_y = 298;
const double knob_radius = 27;
const double label_y = control_y - 1.65 * knob_radius;
const double lamp_x = 887;
const double lamp_y = control_y;
const double lamp_radius = 20;
const double bright_x = 220;
const float bright_treble = 5;
const char *const bright_id = "cab.treble";
const Color silkscreen = {0.91, 0.89, 0.85};

enum HeadLayout { simple_head = 1, full_head = 2, capture_head = 4, high_gain_head = 8 };

struct HeadControl {
    KnobSpec spec;
    int layouts;
};

const int tube_heads = simple_head | full_head;
const int every_head = tube_heads | capture_head | high_gain_head;

const HeadControl head_controls[] = {
    {{"GAIN",      "ui.studio_gain",       nullptr,                0.5}, every_head},
    {{"BASS",      "amp.tonestack.Bass",   "amp.tonestack.on_off", 0.5}, tube_heads | capture_head},
    {{"MID",       "amp.tonestack.Middle", "amp.tonestack.on_off", 0.5}, tube_heads | capture_head},
    {{"TREBLE",    "amp.tonestack.Treble", "amp.tonestack.on_off", 0.5}, tube_heads | capture_head},
    {{"MASTER",    "amp2.stage2.gain1",    nullptr,                -6.0}, full_head},
    {{"PRESENCE",  "con.Level",            "con.on_off",           1.0}, full_head | capture_head},
    {{"DEPTH",     "cab.bass",             nullptr,                0.0}, full_head | capture_head},
    {{"LOW",       "highgain.low",         nullptr,                0.5}, high_gain_head},
    {{"MID",       "highgain.mid",         nullptr,                0.5}, high_gain_head},
    {{"HIGH",      "highgain.high",        nullptr,                0.9}, high_gain_head},
    {{"POST",      "highgain.post",        nullptr,                0.3}, high_gain_head},
    {{"RESONANCE", "highgain.resonance",   nullptr,                0.5}, high_gain_head},
    {{"PRESENCE",  "highgain.presence",    nullptr,                0.9}, high_gain_head},
    {{"OUTPUT",    "ui.studio_output",     nullptr,                0.0}, every_head},
};

HeadLayout head_layout(const AmpDesign& design) {
    return design.capture ? capture_head : design.high_gain ? high_gain_head :
        design.full_controls ? full_head : simple_head;
}

std::string knob_art(const AmpDesign& design) {
    return std::string("studio_knob_") + design.key + ".png";
}

} // namespace

KnobPanel::KnobPanel(gx_engine::GxMachineBase& machine_, const std::string& art,
                     const Color& ink_, Label label_side_)
    : machine(machine_), ink(ink_), label_side(label_side_), knob_frames(load_art(machine_, art)),
      canvas_width(1), canvas_height(1), scale(1), offset_x(0), offset_y(0) {
    add_events(Gdk::BUTTON_PRESS_MASK | Gdk::BUTTON_RELEASE_MASK |
               Gdk::BUTTON1_MOTION_MASK | Gdk::SCROLL_MASK);
}

ParameterKnob& KnobPanel::add_knob(const KnobSpec& spec, double x, double y, double radius) {
    knobs.push_back(std::make_unique<ParameterKnob>(machine, spec, knob_frames, ink, label_side));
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

void KnobPanel::set_look(const std::string& art, const Color& color) {
    knob_frames = load_art(machine, art);
    ink = color;
    for (auto& knob : knobs) {
        knob->set_frames(knob_frames);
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
    : KnobPanel(machine_, "studio_knob_metal.png", silkscreen, Label::below) {
    set_canvas(80, 76);
    set_size_request(80, 76);
    add_knob(spec, 40, 30, 20);
}

AmpStack::AmpStack(gx_engine::GxMachineBase& machine_)
    : KnobPanel(machine_, knob_art(current_design(machine_)), current_design(machine_).ink,
                Label::above) {
    set_canvas(1000, 780);
    set_size_request(640, 500);
    for (const HeadControl& control : head_controls) {
        head_knobs.push_back(&add_knob(control.spec, 0, control_y, knob_radius));
    }
    machine.signal_parameter_value<int>("tube.select").connect(
        sigc::hide(sigc::mem_fun(*this, &AmpStack::show_gain_availability)));
    show_gain_availability();
    machine.signal_parameter_value<int>(amp_design_id).connect(
        sigc::hide(sigc::mem_fun(*this, &AmpStack::show_design)));
    show_design();
    machine.signal_parameter_value<float>(studio_gain_id).connect(
        sigc::hide(sigc::mem_fun(*this, &AmpStack::follow_gain)));
    machine.signal_parameter_value<float>(studio_output_id).connect(
        sigc::hide(sigc::mem_fun(*this, &AmpStack::follow_output)));
    machine.signal_parameter_value<int>(nam_color_id).connect(
        sigc::hide(sigc::mem_fun(*this, &AmpStack::show_design)));
    machine.signal_parameter_value<int>(nam_color_id).connect(
        sigc::hide(sigc::mem_fun(*this, &AmpStack::show_cabinet)));
    machine.signal_parameter_value<bool>("cab.on_off").connect(
        sigc::hide(sigc::mem_fun(*this, &AmpStack::follow_output)));
    machine.signal_parameter_value<float>(bright_id).connect(
        sigc::hide(sigc::mem_fun(*this, &AmpStack::refresh)));
    for (const char *id : {"highgain.voicing", "highgain.channel"}) {
        machine.signal_parameter_value<int>(id).connect(
            sigc::hide(sigc::mem_fun(*this, &AmpStack::follow_output)));
    }
    for (const char *id : {"cab.select", cabinet_color_id}) {
        machine.signal_parameter_value<int>(id).connect(
            sigc::hide(sigc::mem_fun(*this, &AmpStack::show_cabinet)));
    }
    show_cabinet();
    for (const char *id : {"amp.tonestack.on_off", "con.on_off", "nam.on_off", "highgain.on_off"}) {
        machine.signal_parameter_value<bool>(id).connect(
            sigc::hide(sigc::mem_fun(*this, &AmpStack::refresh)));
    }
}

void AmpStack::show_design() {
    const AmpDesign& design = current_design(machine);
    head = load_art(machine, head_artwork(machine, design));
    set_look(knob_art(design), design.ink);

    double x = design.full_controls ? 192 : 325;
    const double spacing = design.full_controls ? 89 : 115;
    for (size_t i = 0; i < head_knobs.size(); ++i) {
        const bool visible = head_controls[i].layouts & head_layout(design);
        head_knobs[i]->set_visible(visible);
        if (visible) {
            head_knobs[i]->place(x, control_y, knob_radius);
            x += spacing;
        }
    }
    show_cabinet();
    show_gain_availability();
}

void AmpStack::follow_gain() {
    apply_gain(machine);
}

void AmpStack::follow_output() {
    match_level(machine);
}

bool AmpStack::is_bright() const {
    return machine.get_parameter_value<float>(bright_id) > 0;
}

void AmpStack::show_cabinet() {
    front = load_art(machine, front_artwork(machine));
    speakers = load_art(machine, speaker_artwork(machine));
    match_level(machine);
    refresh();
}

void AmpStack::show_gain_availability() {
    const int no_amp = machine.get_parameter("tube.select").getUpperAsFloat();
    head_knobs.front()->set_available(
        current_design(machine).capture || current_design(machine).high_gain ||
        machine.get_parameter_value<int>("tube.select") != no_amp);
}

std::vector<const char*> AmpStack::power_switches() const {
    if (current_design(machine).capture) {
        return {"nam.on_off"};
    }
    if (current_design(machine).high_gain) {
        return {"highgain.on_off"};
    }
    return {"amp.tonestack.on_off", "con.on_off"};
}

bool AmpStack::is_powered() const {
    const std::vector<const char*> switches = power_switches();
    return std::all_of(switches.begin(), switches.end(),
                       [this](const char *id) { return machine.get_parameter_value<bool>(id); });
}

void AmpStack::toggle_power() {
    const bool on = !is_powered();
    for (const char *id : power_switches()) {
        machine.set_parameter_value(id, on);
    }
}

bool AmpStack::on_canvas_click(double x, double y) {
    if (!current_design(machine).full_controls && std::hypot(x - bright_x, y - control_y) <= knob_radius) {
        machine.set_parameter_value(bright_id, is_bright() ? 0.0f : bright_treble);
        return true;
    }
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
    const AmpDesign& design = current_design(machine);
    cr->set_source_rgb(design.ink.red, design.ink.green, design.ink.blue);
    centered_text(cr, "POWER", lamp_x, label_y, 12);
    if (!design.full_controls) {
        centered_text(cr, "BRIGHT", bright_x, label_y, 12);
        draw_bright_switch(cr);
    }
}

void AmpStack::draw_bright_switch(const Cairo::RefPtr<Cairo::Context>& cr) const {
    const double tip = control_y + (is_bright() ? -20 : 20);
    cr->save();
    cr->set_source_rgb(0.45, 0.45, 0.47);
    cr->arc(bright_x, control_y, 14, 0, 2 * M_PI);
    cr->fill();
    cr->set_source_rgb(0.08, 0.08, 0.09);
    cr->arc(bright_x, control_y, 8, 0, 2 * M_PI);
    cr->fill();
    cr->set_line_cap(Cairo::LINE_CAP_ROUND);
    cr->set_line_width(9);
    cr->set_source_rgb(0.78, 0.78, 0.8);
    cr->move_to(bright_x, control_y);
    cr->line_to(bright_x, tip);
    cr->stroke();
    cr->restore();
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
