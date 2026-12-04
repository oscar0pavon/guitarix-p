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

#include "gx_knob.h"

namespace gx_studio {

namespace {

const double start_angle = 0.75 * M_PI;
const double sweep_angle = 1.5 * M_PI;
const double drag_range = 200;
const double fine_drag_range = 1000;
const double scroll_step = 0.02;
const double cell_per_radius = 80.0 / 30.0;

} // namespace

void centered_text(const Cairo::RefPtr<Cairo::Context>& cr,
                   const std::string& text, double x, double y, double size) {
    cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_BOLD);
    cr->set_font_size(size);
    Cairo::TextExtents extents;
    cr->get_text_extents(text, extents);
    cr->move_to(x - extents.width / 2 - extents.x_bearing, y);
    cr->show_text(text);
    cr->begin_new_path();
}

Cairo::RefPtr<Cairo::ImageSurface> load_art(gx_engine::GxMachineBase& machine,
                                            const std::string& name) {
    return Cairo::ImageSurface::create_from_png(machine.get_options().get_builder_filepath(name));
}

ParameterKnob::ParameterKnob(gx_engine::GxMachineBase& machine_, const KnobSpec& spec_,
                             const Cairo::RefPtr<Cairo::ImageSurface>& frames_, const Color& ink_,
                             Label label_side_)
    : machine(machine_), spec(spec_), frames(frames_), ink(ink_),
      label_side(label_side_), visible(true), center_x(0), center_y(0), radius(1), available(true) {
    machine.signal_parameter_value<float>(spec.id).connect(
        sigc::hide(sigc::mem_fun(*this, &ParameterKnob::emit_changed)));
    if (spec.switch_id) {
        machine.signal_parameter_value<bool>(spec.switch_id).connect(
            sigc::hide(sigc::mem_fun(*this, &ParameterKnob::emit_changed)));
    }
}

void ParameterKnob::emit_changed() {
    changed();
}

void ParameterKnob::place(double x, double y, double radius_) {
    center_x = x;
    center_y = y;
    radius = radius_;
}

bool ParameterKnob::contains(double x, double y) const {
    return visible && std::hypot(x - center_x, y - center_y) <= radius;
}

bool ParameterKnob::label_contains(double x, double y) const {
    const double side = label_side == Label::above ? -1 : 1;
    const double distance = side * (y - center_y);
    return visible && std::abs(x - center_x) <= 1.5 * radius &&
        distance > 1.4 * radius && distance <= 2.2 * radius;
}

bool ParameterKnob::is_module_on() const {
    return !spec.switch_id || machine.get_parameter_value<bool>(spec.switch_id);
}

bool ParameterKnob::is_enabled() const {
    return available && is_module_on();
}

void ParameterKnob::set_available(bool v) {
    available = v;
    changed();
}

void ParameterKnob::toggle_module() {
    if (spec.switch_id) {
        machine.set_parameter_value(spec.switch_id, !is_module_on());
        changed();
    }
}

void ParameterKnob::reset() {
    machine.set_parameter_value(spec.id, spec.default_value);
    changed();
}

double ParameterKnob::position() const {
    const gx_engine::Parameter& p = machine.get_parameter(spec.id);
    const float lower = p.getLowerAsFloat();
    return (machine.get_parameter_value<float>(spec.id) - lower) / (p.getUpperAsFloat() - lower);
}

void ParameterKnob::set_position(double position_) {
    const gx_engine::Parameter& p = machine.get_parameter(spec.id);
    const float lower = p.getLowerAsFloat();
    const float upper = p.getUpperAsFloat();
    const float step = p.getStepAsFloat();
    const float value = lower + std::clamp(position_, 0.0, 1.0) * (upper - lower);
    machine.set_parameter_value(spec.id, std::clamp(std::round(value / step) * step, lower, upper));
    changed();
}

void ParameterKnob::draw_dots(const Cairo::RefPtr<Cairo::Context>& cr, double alpha) const {
    cr->set_source_rgba(ink.red, ink.green, ink.blue, alpha);
    for (int dot = 0; dot <= 6; ++dot) {
        const double a = start_angle + sweep_angle * dot / 6;
        cr->arc(center_x + 1.34 * radius * std::cos(a), center_y + 1.34 * radius * std::sin(a),
                radius / 13, 0, 2 * M_PI);
        cr->fill();
    }
}

void ParameterKnob::draw_frame(const Cairo::RefPtr<Cairo::Context>& cr) const {
    const int size = frames->get_height();
    const int last = frames->get_width() / size - 1;
    const int frame = std::lround(std::clamp(position(), 0.0, 1.0) * last);
    const double scale = radius * cell_per_radius / size;

    cr->save();
    cr->translate(center_x - scale * size / 2, center_y - scale * size / 2);
    cr->scale(scale, scale);
    cr->rectangle(0, 0, size, size);
    cr->clip();
    cr->set_source(frames, -frame * size, 0);
    cr->paint();
    cr->restore();
}

void ParameterKnob::draw(const Cairo::RefPtr<Cairo::Context>& cr, bool dragged) const {
    if (!visible) {
        return;
    }
    const double alpha = is_enabled() ? 1.0 : 0.45;
    draw_dots(cr, alpha);
    draw_frame(cr);

    std::string text = spec.label;
    if (dragged) {
        char value[16];
        std::snprintf(value, sizeof(value), "%.2f", machine.get_parameter_value<float>(spec.id));
        text = value;
    }
    cr->set_source_rgba(ink.red, ink.green, ink.blue, alpha);
    const double baseline = label_side == Label::above ? -1.65 : 1.95;
    centered_text(cr, text, center_x, center_y + baseline * radius, std::max(10.0, 0.45 * radius));
}

bool KnobDrag::press(ParameterKnob& knob, const GdkEventButton& event) {
    if (event.type == GDK_2BUTTON_PRESS) {
        dragged = nullptr;
        knob.reset();
    } else {
        dragged = &knob;
        last_y = event.y;
        position = knob.position();
    }
    return true;
}

bool KnobDrag::motion(const GdkEventMotion& event) {
    if (!dragged) {
        return false;
    }
    const double range = (event.state & GDK_SHIFT_MASK) ? fine_drag_range : drag_range;
    position = std::clamp(position + (last_y - event.y) / range, 0.0, 1.0);
    last_y = event.y;
    dragged->set_position(position);
    return true;
}

bool KnobDrag::scroll(ParameterKnob& knob, const GdkEventScroll& event) {
    if (event.direction != GDK_SCROLL_UP && event.direction != GDK_SCROLL_DOWN) {
        return false;
    }
    const double direction = event.direction == GDK_SCROLL_UP ? 1 : -1;
    knob.set_position(knob.position() + direction * scroll_step);
    return true;
}

} // namespace gx_studio
