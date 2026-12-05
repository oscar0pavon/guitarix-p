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

#ifndef GX_RIGS_H
#define GX_RIGS_H

#include <string>
#include <vector>

#include <glibmm/ustring.h>
#include <sigc++/sigc++.h>

namespace gx_engine { class GxMachineBase; }
namespace gx_system { class PresetFileGui; }

namespace gx_studio {

// A rig is one sound: a preset in the bank Rigs.
class Rigs: public sigc::trackable {
public:
    explicit Rigs(gx_engine::GxMachineBase& machine);

    std::vector<Glib::ustring> names() const;
    const Glib::ustring& current() const { return loaded; }
    void load(const Glib::ustring& name);
    void save(const Glib::ustring& name);

    // the rigs or the loaded one are different
    sigc::signal<void>& signal_changed() { return changed; }

private:
    gx_engine::GxMachineBase& machine;
    Glib::ustring loaded;
    sigc::signal<void> changed;

    gx_system::PresetFileGui *bank() const;
    void follow_selection();
};

} // namespace gx_studio

#endif // GX_RIGS_H
