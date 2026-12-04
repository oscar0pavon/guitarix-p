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

#include "gx_gigs.h"
#include "gx_amp_design.h"

namespace gx_studio {

namespace {

const char *const bank_name = "Gigs";

// what apply_gain() writes. A gig keeps its own values of these, which may
// have been changed by hand since the Gain knob was last turned
const char *const gain_targets[] = {
    "amp2.stage1.Pregain", "gxdistortion.drive", "nam.input", "highgain.pre",
    "rectifier.pre", "triple.pre",
};

} // namespace

Gigs::Gigs(gx_engine::GxMachineBase& machine_): machine(machine_) {
    machine.signal_presetlist_changed().connect(changed.make_slot());
    machine.signal_selection_changed().connect(
        sigc::mem_fun(*this, &Gigs::follow_selection));
    follow_selection();
}

gx_system::PresetFileGui *Gigs::bank() const {
    for (auto bank = machine.bank_begin(); bank != machine.bank_end(); ++bank) {
        gx_system::PresetFileGui *file = *bank;
        if (file->get_name() == bank_name) {
            return file;
        }
    }
    return nullptr;
}

std::vector<Glib::ustring> Gigs::names() const {
    std::vector<Glib::ustring> names;
    if (gx_system::PresetFileGui *file = bank()) {
        for (auto entry = file->begin(); entry != file->end(); ++entry) {
            names.push_back(entry->name);
        }
    }
    return names;
}

void Gigs::follow_selection() {
    loaded = machine.setting_is_preset() && machine.get_current_bank() == bank_name ?
        machine.get_current_name() : Glib::ustring();
    changed();
}

void Gigs::load(const Glib::ustring& name) {
    gx_system::PresetFileGui *file = bank();
    if (!file) {
        return;
    }
    machine.load_preset(file, name);

    std::vector<float> kept;
    for (const char *id : gain_targets) {
        kept.push_back(machine.get_parameter_value<float>(id));
    }
    machine.set_parameter_value(studio_gain_id,
                                machine.get_parameter_value<float>("ui.gig_gain"));
    for (size_t i = 0; i < kept.size(); ++i) {
        machine.set_parameter_value(gain_targets[i], kept[i]);
    }
    machine.set_parameter_value(studio_output_id,
                                machine.get_parameter_value<float>("ui.gig_output"));
    match_level(machine);

    loaded = name;
    changed();
}

void Gigs::save(const Glib::ustring& name) {
    gx_system::PresetFileGui *file = bank();
    if (!file) {
        file = machine.bank_insert_new(bank_name);
    }
    if (!file) {
        gx_print_warning("gigs", "cannot create the bank for them");
        return;
    }
    machine.set_parameter_value("ui.gig_gain",
                                machine.get_parameter_value<float>(studio_gain_id));
    machine.set_parameter_value("ui.gig_output",
                                machine.get_parameter_value<float>(studio_output_id));
    machine.pf_save(*file, name);
    loaded = name;
    changed();
}

} // namespace gx_studio
