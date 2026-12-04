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

#include "gx_pedal_board.h"

namespace gx_studio {

namespace {

const double pedal_width = 190;
const double pedal_height = 380;
const double switch_x = 95;
const double switch_y = 285;
const double switch_radius = 30;
const double led_x = 142;
const double knob_radius = 24;
const double knob_places[][2] = {{55, 85}, {135, 85}, {95, 180}};
const Color silkscreen = {0.91, 0.89, 0.85};

struct Pedal {
    const char *name;
    const char *artwork;
    const char *switch_id;
    KnobSpec knobs[3];
};

const Pedal pedals[] = {
    {"OVERDRIVE", "studio_pedal_od.png", "ts9sim.on_off", {
        {"DRIVE", "ts9sim.drive",  "ts9sim.on_off", 0.35},
        {"LEVEL", "ts9sim.level",  "ts9sim.on_off", -6.0},
        {"TONE",  "ts9sim.tone",   "ts9sim.on_off", 400},
    }},
    {"DISTORTION", "studio_pedal_dist.png", "gx_distortion.on_off", {
        {"DIST",  "gx_distortion.drive",     "gx_distortion.on_off", 0.6},
        {"LEVEL", "gx_distortion.gain",      "gx_distortion.on_off", 2.0},
        {"HIGH",  "gx_distortion.high_gain", "gx_distortion.on_off", 10},
    }},
};

} // namespace

PedalBoard::PedalBoard(gx_engine::GxMachineBase& machine_)
    : KnobPanel(machine_, "studio_knob_metal.png", silkscreen, Label::above) {
    const int count = std::end(pedals) - std::begin(pedals);
    set_canvas(count * pedal_width, pedal_height);
    set_size_request(count * pedal_width, pedal_height);

    double left = 0;
    for (const Pedal& pedal : pedals) {
        artwork.push_back(load_art(machine, pedal.artwork));
        for (int i = 0; i < 3; ++i) {
            add_knob(pedal.knobs[i], left + knob_places[i][0], knob_places[i][1], knob_radius);
        }
        machine.signal_parameter_value<bool>(pedal.switch_id).connect(
            sigc::hide(sigc::mem_fun(*this, &PedalBoard::refresh)));
        left += pedal_width;
    }
}

void PedalBoard::draw_background(const Cairo::RefPtr<Cairo::Context>& cr) {
    double left = 0;
    for (size_t i = 0; i < artwork.size(); ++i) {
        cr->save();
        cr->translate(left, 0);
        cr->scale(0.5, 0.5);
        cr->set_source(artwork[i], 0, 0);
        cr->paint();
        cr->restore();

        cr->set_source_rgb(silkscreen.red, silkscreen.green, silkscreen.blue);
        centered_text(cr, pedals[i].name, left + switch_x, 345, 15);
        if (machine.get_parameter_value<bool>(pedals[i].switch_id)) {
            auto glow = Cairo::RadialGradient::create(left + led_x, switch_y, 1, left + led_x, switch_y, 16);
            glow->add_color_stop_rgba(0, 1.0, 0.9, 0.8, 1.0);
            glow->add_color_stop_rgba(0.3, 1.0, 0.15, 0.08, 0.95);
            glow->add_color_stop_rgba(1, 1.0, 0.15, 0.08, 0.0);
            cr->set_source(glow);
            cr->arc(left + led_x, switch_y, 16, 0, 2 * M_PI);
            cr->fill();
        }
        left += pedal_width;
    }
}

bool PedalBoard::on_canvas_click(double x, double y) {
    double left = 0;
    for (const Pedal& pedal : pedals) {
        if (std::hypot(x - left - switch_x, y - switch_y) <= switch_radius) {
            machine.set_parameter_value(pedal.switch_id, !machine.get_parameter_value<bool>(pedal.switch_id));
            return true;
        }
        left += pedal_width;
    }
    return false;
}

} // namespace gx_studio
