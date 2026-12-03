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

#include "gx_studio_window.h"

namespace gx_studio {

const char *const product_name = "Guitarix";

namespace {

const KnobSpec input_spec  = {"INPUT",  "gain.gain",            "gain.on_off",       0.0};
const KnobSpec gate_spec   = {"GATE",   "noise_gate.threshold", "noise_gate.on_off", 0.017};
const KnobSpec output_spec = {"OUTPUT", "amp.out_master",       nullptr,             0.0};

const char *const style = R"(
#studio { background: #121214; }
#studio label { color: #e8e4da; }
#studio .title { font-size: 20px; font-weight: bold; }
#studio button, #studio combobox button {
    background: #242427; color: #e8e4da; border: 1px solid #3a3a3e;
    border-radius: 6px; box-shadow: none; text-shadow: none; padding: 6px 12px;
}
#studio button label, #studio button box, #studio button cellview { background: transparent; }
#studio button:hover { background: #303034; }
#studio button:checked { background: #8a2420; }
)";

} // namespace

StudioWindow::StudioWindow(gx_engine::GxMachineBase& machine_)
    : machine(machine_),
      layout(Gtk::ORIENTATION_VERTICAL),
      top_bar(Gtk::ORIENTATION_HORIZONTAL, 8),
      title(product_name),
      previous_button("<"),
      next_button(">"),
      mute_button("Mute"),
      classic_button("Classic view"),
      input_knob(machine_, input_spec),
      gate_knob(machine_, gate_spec),
      output_knob(machine_, output_spec),
      amp_stack(machine_) {
    set_name("studio");
    set_title(product_name);
    set_default_size(1000, 880);
    load_style();
    build_top_bar();

    layout.pack_start(top_bar, Gtk::PACK_SHRINK);
    layout.pack_start(amp_stack, Gtk::PACK_EXPAND_WIDGET);
    add(layout);

    preset_changed = preset_box.signal_changed().connect(
        sigc::mem_fun(*this, &StudioWindow::on_preset_chosen));
    previous_button.signal_clicked().connect(
        sigc::bind(sigc::mem_fun(*this, &StudioWindow::step_preset), -1));
    next_button.signal_clicked().connect(
        sigc::bind(sigc::mem_fun(*this, &StudioWindow::step_preset), 1));
    mute_toggled = mute_button.signal_toggled().connect(
        sigc::mem_fun(*this, &StudioWindow::on_mute_toggled));
    classic_button.signal_clicked().connect([this]() { classic_view(); });
    machine.signal_presetlist_changed().connect(
        sigc::mem_fun(*this, &StudioWindow::fill_presets));
    machine.signal_selection_changed().connect(
        sigc::mem_fun(*this, &StudioWindow::show_current_preset));
    machine.signal_state_change().connect(
        sigc::mem_fun(*this, &StudioWindow::show_engine_state));

    fill_presets();
    show_engine_state(machine.get_state());
    layout.show_all();
}

void StudioWindow::load_style() {
    auto provider = Gtk::CssProvider::create();
    provider->load_from_data(style);
    Gtk::StyleContext::add_provider_for_screen(
        Gdk::Screen::get_default(), provider, GTK_STYLE_PROVIDER_PRIORITY_USER);
}

void StudioWindow::build_top_bar() {
    top_bar.set_border_width(10);
    title.get_style_context()->add_class("title");
    for (Gtk::Widget *w : std::initializer_list<Gtk::Widget*>{
             &previous_button, &preset_box, &next_button, &mute_button, &classic_button}) {
        w->set_valign(Gtk::ALIGN_CENTER);
    }
    preset_box.set_size_request(280, -1);

    top_bar.pack_start(input_knob, Gtk::PACK_SHRINK);
    top_bar.pack_start(gate_knob, Gtk::PACK_SHRINK);
    top_bar.pack_start(title, Gtk::PACK_SHRINK, 16);

    auto presets_group = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 4));
    presets_group->pack_start(previous_button, Gtk::PACK_SHRINK);
    presets_group->pack_start(preset_box, Gtk::PACK_SHRINK);
    presets_group->pack_start(next_button, Gtk::PACK_SHRINK);
    top_bar.set_center_widget(*presets_group);

    top_bar.pack_end(output_knob, Gtk::PACK_SHRINK);
    top_bar.pack_end(classic_button, Gtk::PACK_SHRINK);
    top_bar.pack_end(mute_button, Gtk::PACK_SHRINK);
}

void StudioWindow::fill_presets() {
    preset_changed.block();
    presets.clear();
    preset_box.remove_all();
    for (auto bank = machine.bank_begin(); bank != machine.bank_end(); ++bank) {
        gx_system::PresetFileGui *file = *bank;
        for (auto entry = file->begin(); entry != file->end(); ++entry) {
            presets.emplace_back(file, entry->name);
            preset_box.append(file->get_name() + " / " + entry->name);
        }
    }
    preset_changed.unblock();
    show_current_preset();
}

void StudioWindow::show_current_preset() {
    int active = -1;
    if (machine.setting_is_preset()) {
        for (size_t i = 0; i < presets.size(); ++i) {
            if (presets[i].first->get_name() == machine.get_current_bank() &&
                presets[i].second == machine.get_current_name()) {
                active = i;
            }
        }
    }
    preset_changed.block();
    preset_box.set_active(active);
    preset_changed.unblock();
}

void StudioWindow::on_preset_chosen() {
    const int row = preset_box.get_active_row_number();
    if (row >= 0) {
        machine.load_preset(presets[row].first, presets[row].second);
    }
}

void StudioWindow::step_preset(int direction) {
    const int count = presets.size();
    if (!count) {
        return;
    }
    const int row = preset_box.get_active_row_number();
    preset_box.set_active(row < 0 ? 0 : (row + direction + count) % count);
}

void StudioWindow::on_mute_toggled() {
    machine.set_state(mute_button.get_active() ? gx_engine::kEngineOff : gx_engine::kEngineOn);
}

void StudioWindow::show_engine_state(int state) {
    mute_toggled.block();
    mute_button.set_active(state == gx_engine::kEngineOff);
    mute_toggled.unblock();
}

} // namespace gx_studio
