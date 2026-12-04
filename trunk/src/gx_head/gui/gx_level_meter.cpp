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

#include "gx_level_meter.h"

namespace gx_studio {

namespace {

const double floor_db = -60;
const double fall_db = 1.5;
const double warning_db = -12;
const int clip_updates = 25;
const int width = 8;

} // namespace

LevelMeter::LevelMeter(gx_engine::GxMachineBase& machine_, const std::string& id_)
    : machine(machine_), id(id_), level(floor_db), clip_hold(0) {
    set_size_request(width, 64);
    set_valign(Gtk::ALIGN_CENTER);
    machine.signal_parameter_value<float>(id).connect(
        sigc::mem_fun(*this, &LevelMeter::on_level));
    machine.set_update_parameter(this, id, true);
}

LevelMeter::~LevelMeter() {
    machine.set_update_parameter(this, id, false);
}

void LevelMeter::on_level(float amplitude) {
    const double db = 20 * std::log10(std::max(amplitude, 1e-6f));
    level = std::clamp(std::max(db, level - fall_db), floor_db, 0.0);
    clip_hold = amplitude >= 1.0 ? clip_updates : std::max(clip_hold - 1, 0);
    queue_draw();
}

bool LevelMeter::on_draw(const Cairo::RefPtr<Cairo::Context>& cr) {
    const double height = get_allocated_height();
    const double filled = height * (1 - level / floor_db);

    cr->set_source_rgb(0.16, 0.16, 0.18);
    cr->rectangle(0, 0, width, height);
    cr->fill();

    if (clip_hold) {
        cr->set_source_rgb(1.0, 0.15, 0.1);
    } else if (level > warning_db) {
        cr->set_source_rgb(0.95, 0.75, 0.2);
    } else {
        cr->set_source_rgb(0.9, 0.9, 0.88);
    }
    cr->rectangle(0, height - filled, width, filled);
    cr->fill();
    return true;
}

} // namespace gx_studio
