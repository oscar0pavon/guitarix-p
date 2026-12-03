#pragma once

#include <utility>
#include <vector>

#include "gx_knob_panel.h"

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
    TopKnob input_knob;
    TopKnob gate_knob;
    TopKnob output_knob;
    AmpStack amp_stack;
    std::vector<std::pair<gx_system::PresetFileGui*, Glib::ustring>> presets;
    sigc::connection preset_changed;
    sigc::connection mute_toggled;
    sigc::signal<void> classic_view;

    void load_style();
    void build_top_bar();
    void fill_presets();
    void show_current_preset();
    void on_preset_chosen();
    void step_preset(int direction);
    void on_mute_toggled();
    void show_engine_state(int state);
};

} // namespace gx_studio
