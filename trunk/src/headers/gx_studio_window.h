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

#include <utility>
#include <vector>

#include "gx_knob_panel.h"
#include "gx_level_meter.h"
#include "gx_pedal_board.h"

namespace gx_system { class PresetFileGui; }

namespace gx_studio {

extern const char *const product_name;

class StudioWindow: public Gtk::Window {
public:
    explicit StudioWindow(gx_engine::GxMachineBase& machine);

    sigc::signal<void>& signal_classic_view() { return classic_view; }

private:
    gx_engine::GxMachineBase& machine;
    Gtk::Box layout;
    Gtk::Box top_bar;
    Gtk::Label title;
    Gtk::Button previous_button;
    Gtk::ComboBoxText preset_box;
    Gtk::Button next_button;
    Gtk::ToggleButton mute_button;
    Gtk::Button classic_button;
    LevelMeter input_meter;
    LevelMeter output_meter;
    TopKnob input_knob;
    TopKnob gate_knob;
    TopKnob output_knob;
    Gtk::Box amp_bar;
    std::vector<Gtk::Button*> amp_buttons;
    Gtk::Box model_bar;
    Gtk::Label model_label;
    Gtk::ComboBoxText model_box;
    Gtk::Label voicing_label;
    Gtk::ComboBoxText voicing_box;
    Gtk::Label mode_label;
    Gtk::ComboBoxText mode_box;
    Gtk::Label replacement_label;
    Gtk::Button capture_button;
    Gtk::Label capture_label;
    Gtk::ComboBoxText nam_color_box;
    Gtk::CheckButton cabinet_check;
    Gtk::Button impulse_button;
    Gtk::CheckButton impulse_check;
    Gtk::Box cabinet_bar;
    Gtk::Label cabinet_label;
    Gtk::ComboBoxText cabinet_box;
    Gtk::Label color_label;
    Gtk::ComboBoxText color_box;
    AmpStack amp_stack;
    Gtk::Box stage;
    PedalBoard pedal_board;
    Gtk::ToggleButton pedals_button;
    std::vector<std::pair<gx_system::PresetFileGui*, Glib::ustring>> presets;
    sigc::connection preset_changed;
    sigc::connection mute_toggled;
    sigc::signal<void> classic_view;

    void load_style();
    void build_top_bar();
    void build_amp_bar();
    void choose_amp(int index);
    void show_current_amp();
    void build_model_bar();
    void bind_choice(Gtk::ComboBoxText& box, const char *id, int first = 0);
    void build_cabinet_bar();
    void choose_capture();
    bool has_impulse();
    void choose_impulse();
    std::string choose_file(const std::string& title, const std::string& pattern,
                            const std::string& folder);
    void show_capture_controls();
    bool show_replacements();
    void fill_presets();
    void show_current_preset();
    void on_preset_chosen();
    void step_preset(int direction);
    void on_mute_toggled();
    void show_engine_state(int state);
};

} // namespace gx_studio
