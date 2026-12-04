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

const char *const model_id = "tube.select";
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
#studio button label, #studio button box, #studio button cellview,
#studio checkbutton label { background: transparent; }
#studio checkbutton { background: transparent; }
#studio button:hover { background: #303034; }
#studio button:checked { background: #8a2420; }
#studio button.amp { padding: 4px; border: 2px solid #242427; }
#studio button.amp.selected { border-color: #e8e4da; background: #303034; }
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
      input_meter(machine_, "inputmeter.level"),
      output_meter(machine_, "maxlevel.left"),
      input_knob(machine_, input_spec),
      gate_knob(machine_, gate_spec),
      output_knob(machine_, output_spec),
      amp_bar(Gtk::ORIENTATION_HORIZONTAL, 8),
      model_bar(Gtk::ORIENTATION_HORIZONTAL, 8),
      model_label("Tubes"),
      voicing_label("Voicing"),
      mode_label("Mode"),
      capture_button("Load .nam file"),
      cabinet_check("Cabinet on"),
      impulse_button("Load cabinet .wav"),
      impulse_check("No impulse loaded"),
      cabinet_bar(Gtk::ORIENTATION_HORIZONTAL, 8),
      cabinet_label("Cabinet"),
      color_label("Color"),
      amp_stack(machine_),
      stage(Gtk::ORIENTATION_HORIZONTAL, 8),
      pedal_board(machine_),
      pedals_button("Pedals") {
    set_name("studio");
    set_title(product_name);
    set_default_size(1380, 960);
    load_style();
    build_top_bar();
    build_amp_bar();
    build_model_bar();
    build_cabinet_bar();

    layout.pack_start(top_bar, Gtk::PACK_SHRINK);
    layout.pack_start(amp_bar, Gtk::PACK_SHRINK);
    layout.pack_start(model_bar, Gtk::PACK_SHRINK);
    layout.pack_start(cabinet_bar, Gtk::PACK_SHRINK, 6);
    stage.pack_start(pedal_board, Gtk::PACK_SHRINK);
    stage.pack_start(amp_stack, Gtk::PACK_EXPAND_WIDGET);
    layout.pack_start(stage, Gtk::PACK_EXPAND_WIDGET);
    pedals_button.set_active(true);
    pedals_button.signal_toggled().connect(
        [this]() { pedal_board.set_visible(pedals_button.get_active()); });
    cabinet_bar.pack_start(pedals_button, Gtk::PACK_SHRINK, 8);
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
    show_capture_controls();
    machine.signal_parameter_value<int>(amp_design_id).connect(
        sigc::hide(sigc::mem_fun(*this, &StudioWindow::show_capture_controls)));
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

    top_bar.pack_start(input_meter, Gtk::PACK_SHRINK);
    top_bar.pack_start(input_knob, Gtk::PACK_SHRINK);
    top_bar.pack_start(gate_knob, Gtk::PACK_SHRINK);
    top_bar.pack_start(title, Gtk::PACK_SHRINK, 16);

    auto presets_group = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 4));
    presets_group->pack_start(previous_button, Gtk::PACK_SHRINK);
    presets_group->pack_start(preset_box, Gtk::PACK_SHRINK);
    presets_group->pack_start(next_button, Gtk::PACK_SHRINK);
    top_bar.set_center_widget(*presets_group);

    top_bar.pack_end(output_meter, Gtk::PACK_SHRINK);
    top_bar.pack_end(output_knob, Gtk::PACK_SHRINK);
    top_bar.pack_end(classic_button, Gtk::PACK_SHRINK);
    top_bar.pack_end(mute_button, Gtk::PACK_SHRINK);
}

void StudioWindow::build_amp_bar() {
    amp_bar.set_halign(Gtk::ALIGN_CENTER);
    for (const AmpDesign& design : amp_designs) {
        auto artwork = Gdk::Pixbuf::create_from_file(
            machine.get_options().get_builder_filepath(head_artwork(machine, design)));
        auto head = Gdk::Pixbuf::create_subpixbuf(artwork, 80, 0, 1840, 722);
        auto image = Gtk::manage(new Gtk::Image(
            head->scale_simple(150, 59, Gdk::INTERP_BILINEAR)));

        auto content = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
        content->pack_start(*image, Gtk::PACK_SHRINK);
        content->pack_start(*Gtk::manage(new Gtk::Label(design.name)), Gtk::PACK_SHRINK);

        auto button = Gtk::manage(new Gtk::Button());
        button->add(*content);
        button->get_style_context()->add_class("amp");
        button->signal_clicked().connect(sigc::bind(
            sigc::mem_fun(*this, &StudioWindow::choose_amp), amp_buttons.size()));
        amp_buttons.push_back(button);
        amp_bar.pack_start(*button, Gtk::PACK_SHRINK);
    }
    machine.signal_parameter_value<int>(amp_design_id).connect(
        sigc::hide(sigc::mem_fun(*this, &StudioWindow::show_current_amp)));
    show_current_amp();
}

void StudioWindow::choose_amp(int index) {
    apply_design(machine, index);
}

void StudioWindow::show_current_amp() {
    const int current = machine.get_parameter_value<int>(amp_design_id);
    for (size_t i = 0; i < amp_buttons.size(); ++i) {
        auto style = amp_buttons[i]->get_style_context();
        if (static_cast<int>(i) == current) {
            style->add_class("selected");
        } else {
            style->remove_class("selected");
        }
    }
}

void StudioWindow::build_model_bar() {
    const value_pair *names = machine.get_parameter(model_id).getValueNames();
    for (const value_pair *name = names; name->value_id; ++name) {
        const bool no_amp = !(name + 1)->value_id;
        model_box.append(no_amp ? "No amp" : gx_engine::Parameter::value_label(*name));
    }
    model_bar.set_halign(Gtk::ALIGN_CENTER);
    model_bar.pack_start(model_label, Gtk::PACK_SHRINK);
    model_bar.pack_start(model_box, Gtk::PACK_SHRINK);
    for (const char *name : {"Tight", "Thick"}) {
        voicing_box.append(name);
    }
    model_bar.pack_start(voicing_label, Gtk::PACK_SHRINK);
    model_bar.pack_start(voicing_box, Gtk::PACK_SHRINK);
    for (const char *name : {"Clean", "Crunch"}) {
        mode_box.append(name);
    }
    model_bar.pack_start(mode_label, Gtk::PACK_SHRINK);
    model_bar.pack_start(mode_box, Gtk::PACK_SHRINK);
    model_bar.pack_start(replacement_label, Gtk::PACK_SHRINK, 12);
    model_bar.pack_start(capture_button, Gtk::PACK_SHRINK);
    model_bar.pack_start(capture_label, Gtk::PACK_SHRINK);
    capture_button.signal_clicked().connect(
        sigc::mem_fun(*this, &StudioWindow::choose_capture));
    show_replacements();
    Glib::signal_timeout().connect(
        sigc::mem_fun(*this, &StudioWindow::show_replacements), 500);

    bind_choice(model_box, model_id);
    bind_choice(voicing_box, "highgain.voicing");
    bind_choice(mode_box, "highgain.channel", 1);
}

void StudioWindow::build_cabinet_bar() {
    const value_pair *names = machine.get_parameter("cab.select").getValueNames();
    for (const value_pair *name = names; name->value_id; ++name) {
        cabinet_box.append(gx_engine::Parameter::value_label(*name));
    }
    for (const CabinetColor& color : cabinet_colors) {
        color_box.append(color.name);
    }
    cabinet_bar.set_halign(Gtk::ALIGN_CENTER);
    cabinet_bar.pack_start(cabinet_label, Gtk::PACK_SHRINK);
    cabinet_bar.pack_start(cabinet_box, Gtk::PACK_SHRINK);
    cabinet_bar.pack_start(color_label, Gtk::PACK_SHRINK, 8);
    cabinet_bar.pack_start(color_box, Gtk::PACK_SHRINK);
    for (const CabinetColor& color : nam_colors) {
        nam_color_box.append(color.name);
    }
    cabinet_bar.pack_start(nam_color_box, Gtk::PACK_SHRINK);
    cabinet_bar.pack_start(cabinet_check, Gtk::PACK_SHRINK, 8);
    bind_choice(nam_color_box, nam_color_id);
    cabinet_check.set_active(machine.get_parameter_value<bool>("cab.on_off"));
    cabinet_check.signal_toggled().connect([this]() {
        if (cabinet_check.get_active() && impulse_check.get_active()) {
            use_impulse(machine, false);
        }
        machine.set_parameter_value("cab.on_off", cabinet_check.get_active());
    });
    machine.signal_parameter_value<bool>("cab.on_off").connect(
        [this](bool on) { cabinet_check.set_active(on); });
    cabinet_bar.pack_start(impulse_button, Gtk::PACK_SHRINK);
    cabinet_bar.pack_start(impulse_check, Gtk::PACK_SHRINK);
    impulse_button.signal_clicked().connect(sigc::mem_fun(*this, &StudioWindow::choose_impulse));
    impulse_check.set_active(machine.get_parameter_value<bool>("jconv_mono.on_off"));
    impulse_check.signal_toggled().connect([this]() {
        if (impulse_check.get_active() != machine.get_parameter_value<bool>("jconv_mono.on_off")) {
            use_impulse(machine, impulse_check.get_active());
        }
    });
    machine.signal_parameter_value<bool>("jconv_mono.on_off").connect(
        [this](bool on) { impulse_check.set_active(on); });
    bind_choice(cabinet_box, "cab.select");
    bind_choice(color_box, cabinet_color_id);
}

void StudioWindow::bind_choice(Gtk::ComboBoxText& box, const char *id, int first) {
    box.set_active(machine.get_parameter_value<int>(id) - first);
    box.signal_changed().connect([this, &box, id, first]() {
        if (box.get_active_row_number() >= 0) {
            machine.set_parameter_value(id, box.get_active_row_number() + first);
        }
    });
    machine.signal_parameter_value<int>(id).connect([&box, first](int value) {
        box.set_active(value - first);
    });
}

bool StudioWindow::show_replacements() {
    const AmpDesign& design = current_design(machine);
    const std::string names = design.capture || design.high_gain ?
        "" : active_replacements(machine);
    impulse_check.set_label(has_impulse() ?
        impulse_settings(machine).getIRFile().substr(0, 28) : "No impulse loaded");
    impulse_check.set_sensitive(has_impulse());
    replacement_label.set_text(names.empty() ? "" : "Also in the chain: " + names);
    const std::string file = capture_name(machine);
    capture_label.set_text(file.empty() ? "No capture loaded" : file);
    return true;
}

std::string StudioWindow::choose_file(const std::string& title, const std::string& pattern,
                                      const std::string& folder) {
    Gtk::FileChooserDialog dialog(*this, title, Gtk::FILE_CHOOSER_ACTION_OPEN);
    dialog.add_button("Cancel", Gtk::RESPONSE_CANCEL);
    dialog.add_button("Load", Gtk::RESPONSE_ACCEPT);
    auto filter = Gtk::FileFilter::create();
    filter->set_name(pattern);
    filter->add_pattern(pattern);
    dialog.add_filter(filter);
    if (!folder.empty()) {
        dialog.set_current_folder(folder);
    }
    return dialog.run() == Gtk::RESPONSE_ACCEPT ? dialog.get_filename() : "";
}

void StudioWindow::choose_capture() {
    const std::string path = choose_file("Load a NAM capture", "*.nam",
                                         machine.get_parameter_value<std::string>("nam.loadpath"));
    if (!path.empty()) {
        load_capture(machine, path);
    }
}

bool StudioWindow::has_impulse() {
    const std::string file = impulse_settings(machine).getIRFile();
    return !file.empty() && file != "greathall.wav";
}

void StudioWindow::choose_impulse() {
    const std::string folder = has_impulse() ? impulse_settings(machine).getIRDir() :
        machine.get_parameter_value<std::string>("nam.loadpath");
    const std::string path = choose_file("Load a cabinet impulse", "*.wav", folder);
    if (!path.empty()) {
        load_impulse(machine, path);
    }
}

void StudioWindow::show_capture_controls() {
    const bool capture = current_design(machine).capture;
    const bool tubes = !capture && !current_design(machine).high_gain;
    model_label.set_visible(tubes);
    model_box.set_visible(tubes);
    const AmpDesign& design = current_design(machine);
    voicing_label.set_visible(design.high_gain && !design.rhythm);
    voicing_box.set_visible(design.high_gain && !design.rhythm);
    mode_label.set_visible(design.rhythm);
    mode_box.set_visible(design.rhythm);
    color_box.set_visible(!capture);
    capture_button.set_visible(capture);
    capture_label.set_visible(capture);
    nam_color_box.set_visible(capture);
    const bool impulses = takes_impulse(design);
    cabinet_check.set_visible(impulses);
    impulse_button.set_visible(impulses);
    impulse_check.set_visible(impulses);
    show_replacements();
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
