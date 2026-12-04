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

#pragma once

#include <gtkmm.h>
#include <string>

namespace gx_engine { class GxMachineBase; }

namespace gx_studio {

class LevelMeter: public Gtk::DrawingArea {
public:
    LevelMeter(gx_engine::GxMachineBase& machine, const std::string& id);
    ~LevelMeter();

private:
    gx_engine::GxMachineBase& machine;
    const std::string id;
    double level;
    int clip_hold;

    void on_level(float amplitude);
    bool on_draw(const Cairo::RefPtr<Cairo::Context>& cr) override;
};

} // namespace gx_studio
