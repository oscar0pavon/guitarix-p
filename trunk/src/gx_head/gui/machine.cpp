/*
 * Copyright (C) 2013 Andreas Degert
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

#include "guitarix.h"
#include <sys/mman.h>
#ifndef GUITARIX_AS_PLUGIN
#include "jsonrpc_methods.h"
#else
#include "jsonrpc_methods-generated.h"
#endif
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <giomm/resolver.h>
#include <giomm/inetsocketaddress.h>
#ifdef HAVE_BLUEZ
#include <bluetooth/bluetooth.h>
#include <bluetooth/rfcomm.h>
#endif


#if !defined(__APPLE__) && !defined(__FreeBSD__) && !defined(_WINDOWS)
#include <malloc.h>

void set_memory_allocation() {
    // only the pages in use; all of what is mapped took most of a gigabyte
    if (mlockall(MCL_CURRENT | MCL_FUTURE | MCL_ONFAULT))
        gx_print_error("system init", "mlockall failed:");
#if defined(M_TRIM_THRESHOLD) && defined(M_MMAP_MAX)
    mallopt(M_TRIM_THRESHOLD, -1);
    mallopt(M_MMAP_MAX, 0);
#endif
}

#else

void set_memory_allocation() {}

#endif

void lock_rt_memory() {
#ifndef GUITARIX_AS_PLUGIN
#ifndef __APPLE__
    extern char __start_rt_text[], __stop_rt_text[];
    extern char __start_rt_data[], __stop_rt_data[];
    struct {
	char *start;
	long len;
    } regions[] = {
	{ __start_rt_text, __stop_rt_text - __start_rt_text },
	{ __start_rt_data, __stop_rt_data - __start_rt_data },
    };
#ifndef NDEBUG
    long int total_size = 0;
#endif
    set_memory_allocation();
    for (unsigned int i = 0; i < sizeof(regions)/sizeof(regions[0]); i++) {
#ifndef NDEBUG
        total_size +=regions[i].len;
#endif
        if (mlock(regions[i].start, regions[i].len) != 0) {
            gx_print_error(
            "system init",
            boost::format(_("failed to lock memory: %1%")) % strerror(errno));
        }
    }
#ifndef NDEBUG
    fprintf(stderr,"mlock %ld bytes\n",total_size);
#endif
#endif
#endif
}

void unlock_rt_memory() {
#ifndef GUITARIX_AS_PLUGIN
#ifndef __APPLE__    
    extern char __start_rt_text[], __stop_rt_text[];
    extern char __start_rt_data[], __stop_rt_data[];
    struct {
    char *start;
    long len;
    } regions[] = {
    { __start_rt_text, __stop_rt_text - __start_rt_text },
    { __start_rt_data, __stop_rt_data - __start_rt_data },
    };
#ifndef NDEBUG
    long int total_size = 0;
#endif
    for (unsigned int i = 0; i < sizeof(regions)/sizeof(regions[0]); i++) {
#ifndef NDEBUG
        total_size +=regions[i].len;
#endif
        if (munlock(regions[i].start, regions[i].len) != 0) {
            gx_print_error(
            "system init",
            boost::format(_("failed to unlock memory: %1%")) % strerror(errno));      
        }
    }
#ifndef NDEBUG
    fprintf(stderr,"munlock %ld bytes\n",total_size);
#endif  
#endif
#endif
}

namespace gx_engine {

GxMachineBase::GxMachineBase()
    : impresp_list() {
}

GxMachineBase::~GxMachineBase() {
}

void GxMachineBase::set_update_parameter(void *control, const string& id, bool on) {
    if (on) {
	update_map[id].insert(control);
	if (!update_timeout.connected()) {
	    update_timeout = Glib::signal_timeout().connect(
		sigc::mem_fun(*this, &GxMachineBase::update_parameter), 60);
	}
    } else {
	output_listen_map::iterator i = update_map.find(id);
	if (i != update_map.end()) {
	    i->second.erase(control);
	    if (i->second.empty()) {
		update_map.erase(id);
	    }
	}
	if (update_map.empty()) {
	    update_timeout.disconnect();
	}
    }
}


/****************************************************************
 ** GxMachine
 */

void set_engine_mute(GxEngineState s, BoolParameter& p) {
    p.set(s == kEngineOff);
}

void on_engine_mute_changed(bool s, GxEngine& engine) {
    if (s) {
	engine.set_state(kEngineOff);
    } else {
	if (engine.get_state() == kEngineOff) {
	    engine.set_state(kEngineOn);
	}
    }
}

void on_engine_bypass_changed(bool s, GxEngine& engine) {
    if (s) {
	engine.set_state(kEngineBypass);
    } else {
	if (engine.get_state() == kEngineBypass) {
	    engine.set_state(kEngineOn);
	}
    }
}

void GxMachine::process_cmdline_bank_preset() {
#ifndef GUITARIX_AS_PLUGIN
    Glib::ustring sbank = options.get_setbank();
    if (sbank.empty()) {
        return;
    }
    sbank = sbank.lowercase();
    if (sbank.size() < 2) {
        return;
    }
    // banks are lettered from the last one, presets numbered 0 to 9
    const int bank_idx = bank_size() - 1 - static_cast<int>(sbank[0] - 'a');
    Glib::ustring bank = settings.banks.get_name(
        bank_idx >= 0 && bank_idx < bank_size() ? bank_idx : -1);
    int i = (sbank[1] == ':' ? 2 : 1);
    const int preset_idx = std::stoi(sbank.substr(i));
    Glib::ustring preset = get_bank_file(bank)->get_name(
        preset_idx >= 0 && preset_idx <= 9 ? preset_idx : -1);
    options.set_bank_preset(bank, preset);
#endif
}

GxMachine::GxMachine(gx_system::CmdlineOptions& options_):
    GxMachineBase(),
    options(options_),
    engine(options.get_plugin_dir(), gx_engine::get_group_table(), options),
    jack(engine),
    settings(options, jack, engine.stereo_convolver, gx_engine::midi_std_ctr,
	     engine.controller_map, engine),
    tuner_switcher(settings, engine),
    sock(0),
#ifdef HAVE_AVAHI
    avahi_service(0),
#endif
    pmap(engine.get_param()),
    switch_bank() {
    engine.oscilloscope.set_jack(jack);
    process_cmdline_bank_preset();

    /*
    ** setup parameters
    */

    static value_pair starter[] = {
	{ "other", "other" },
	{ "qjackctl", "qjackctl" },
	{ "autostart", "autostart" },
	{0}
    };
    pmap.reg_non_midi_enum_par(
	"ui.jack_starter_idx", "", starter, static_cast<int*>(0), false, 1);
    pmap.reg_non_midi_par("ui.ask_for_jack_starter", (bool*)0, false, true);
    pmap.reg_string("ui.jack_starter", "", 0, "");

    // rack tuner
    gx_engine::get_group_table().insert("racktuner", N_("Rack Tuner"));
    static const value_pair streaming_labels[] = {{"scale"}, {"stream"}, {0}};
    pmap.reg_non_midi_enum_par("racktuner.streaming", "Streaming Mode", streaming_labels, (int*)0, false, 1);
    static const value_pair tuning_labels[] = {{"(Chromatic)"},{"Standard"}, {"Standard/Es"}, {"Open E"}, 
        {"Drop D"},{"Half Step Down"},{"Full Step Down"},{"1 and 1/2 Steps Down"},{"Double Drop D"},{"Drop C"},
        {"Drop C#"},{"Drop B"},{"Drop A#"},{"Drop A"},{"Open D"},{"Open D Minor"}, {"Open G"},{"Open G Minor"},
        {"Open C"},{"Open C#"},{"Open C Minor"},{"Open E7"},{"Open E Minor7"},{"Open G Major7"},{"Open A Minor"},
        {"Open A Minor7"},{"Open A"},{"C Tuning"},{"C# Tuning"},{"Bb Tuning"},{"A to A (Baritone)"},{"Open Dsus2"},
        {"Open Gsus2"},{"G6"},{"Modal G"},{"Overtone"},{"Pentatonic"},{"Minor Third"},{"Major Third"},{"All Fourths"},
        {"Augmented Fourths"},{"Slow Motion"},{"Admiral"},{"Buzzard"},{"Face"},{"Four and Twenty"},{"Ostrich"},{"Capo 200"},
        {"Balalaika"},{"Cittern One"},{"Cittern Two"},{"Dobro"},{"Lefty"},{"Mandoguitar"},{"Rusty Cage"},{"Hardcore"}, {0}};
    pmap.reg_non_midi_enum_par("racktuner.tuning", "Tuning", tuning_labels, (int*)0, false, 0);
    static const value_pair tuning_temperament[] = {{"12-ET"},{"19-ET"},{"24-ET"},{"31-ET"},{"41-ET"},{"53-ET"}, {0}};
    pmap.reg_non_midi_enum_par("racktuner.temperament", "Temperament", tuning_temperament, (int*)0, false, 0);
    pmap.reg_par_non_preset("racktuner.scale_lim", "Limit", 0, 3.0, 1.0, 10.0, 1.0);
    pmap.reg_par_non_preset("ui.tuner_reference_pitch", "?Tuner Reference Pitch", 0, 440, 225, 453, 0.1);
    //pmap.reg_par("racktuner.scale_lim", "Limit", &scale_lim, 3.0, 1.0, 10.0, 1.0); FIXME add in detail view?

    static const value_pair midi_channels[] = {{"--"},{"1"},{"2"},{"3"},{"4"},{"5"},{"6"},{"7"},{"8"},{"9"},{"10"},
        {"11"},{"12"},{"13"},{"14"},{"15"},{"16"}, {0}};
    EnumParameter* ep = pmap.reg_non_midi_enum_par("system.midi_channel", "Midichannel", midi_channels, (int*)0, false, 0);
    ep->signal_changed_int().connect(sigc::mem_fun(this, &GxMachineBase::set_midi_channel));

    pmap.reg_par("ui.live_play_switcher", "Liveplay preset mode" , (bool*)0, false, false)->setSavable(false);
    BoolParameter& up = pmap.reg_par("ui.racktuner", N_("Tuner on/off"), (bool*)0, false, false)->getBool();
    up.signal_changed().connect(
        sigc::mem_fun(this, &GxMachineBase::tuner_switch));
    pmap.reg_non_midi_par("system.show_tuner", (bool*)0, false);
    pmap.reg_non_midi_par("ui.studio_amp", (int*)0, true, 2, 0, 8);
    pmap.reg_non_midi_par("ui.studio_nam_color", (int*)0, true, 0, 0, 5);
    pmap.reg_non_midi_par("ui.studio_impulse", (bool*)0, true);
    pmap.reg_non_midi_par("ui.studio_cabinet_color", (int*)0, true, 2, 0, 4);
    pmap.reg_non_midi_par("ui.studio_gain", (float*)0, false, 0.5, 0.0, 1.0, 0.01);
    pmap.reg_non_midi_par("ui.studio_output", (float*)0, false, 0.0, -20.0, 20.0, 0.1);
    // where the Gain and Output knobs of a rig were, see gx_rigs.cpp
    pmap.reg_non_midi_par("ui.rig_gain", (float*)0, true, 0.5, 0.0, 1.0, 0.01);
    pmap.reg_non_midi_par("ui.rig_output", (float*)0, true, 0.0, -20.0, 20.0, 0.1);
    // how the amp window's cabinet looks, 0 for its own
    // the pedals of the board from the left, 0 for none
    for (int slot = 1; slot <= 8; ++slot) {
        pmap.reg_non_midi_par("ui.rig_pedal_" + std::to_string(slot), (int*)0, true,
                              slot <= 4 ? slot : 0, 0, 8);
    }
    pmap.reg_non_midi_par("ui.rig_cab_color", (int*)0, true, 0, 0, 6);
    pmap.reg_non_midi_par("ui.rig_cab_covering", (int*)0, true, 0, 0, 4);
    pmap.reg_non_midi_par("ui.rig_cab_cloth", (int*)0, true, 0, 0, 4);
    pmap.reg_non_midi_par("system.stick_tuner", (bool*)0, false);
    BoolParameter& mp = pmap.reg_par("system.midiout_tuner", "Tuner midi output",(bool*)0, false, false)->getBool();
    mp.signal_changed().connect(
        sigc::mem_fun(this, &GxMachineBase::tuner_used_by_midi));
    
    pmap.reg_non_midi_par("system.midi_in_preset", (bool*)0, false, false);
    pmap.reg_par_non_preset("ui.liveplay_brightness", "?liveplay_brightness", 0, 1.0, 0.5, 1.0, 0.01);
    pmap.reg_par_non_preset("ui.liveplay_background", "?liveplay_background", 0, 0.8, 0.0, 1.0, 0.01);
    pmap.reg_par("engine.next_preset", "Switch to next preset" , (bool*)0, false, false)->setSavable(false);
    pmap.reg_par("engine.previus_preset", "Switch to previous preset" , (bool*)0, false, false)->setSavable(false);
    BoolParameter& p = pmap.reg_par(
	"engine.mute", "Mute", 0, engine.get_state() == gx_engine::kEngineOff
	)->getBool();
    p.setSavable(false);
    engine.signal_state_change().connect(
	sigc::bind(sigc::ptr_fun(set_engine_mute), sigc::ref(p)));
    p.signal_changed().connect(
	sigc::bind(sigc::ptr_fun(on_engine_mute_changed), sigc::ref(engine)));
    BoolParameter& pb = pmap.reg_par(
	"engine.bypass", "Bypass", 0, engine.get_state() == gx_engine::kEngineBypass
	)->getBool();
    pb.setSavable(false);
    pb.signal_changed().connect(
	sigc::bind(sigc::ptr_fun(on_engine_bypass_changed), sigc::ref(engine)));
    pmap.reg_non_midi_par("ui.mp_s_h", (bool*)0, false);
    pmap.reg_non_midi_par("ui.all_s_h", (bool*)0, false);
    BoolParameter& ip = pmap.reg_par(
      "engine.insert", N_("switch insert ports on/off"), (bool*)0, false, false)->getBool();
    ip.signal_changed().connect(
	sigc::mem_fun(this, &GxMachineBase::set_jack_insert));
#ifndef GUITARIX_AS_PLUGIN
    pmap.reg_par("engine.set_stereo", N_("Stereo on/off"), (bool*)0, false, true);
#endif
    gx_preset::UnitPresetList presetnames;
#ifndef GUITARIX_AS_PLUGIN
    plugin_preset_list_load(pluginlist_lookup_plugin("seq")->get_pdef(), presetnames);
#endif
    for (gx_preset::UnitPresetList::iterator i = presetnames.begin(); i != presetnames.end(); ++i) {
        if (!i->name.empty()) {
            Glib::ustring id = "seq." + i->name;
            Glib::ustring tb = "switch to preset " + i->name;
            BoolParameter& sp = pmap.reg_par(
              id, tb, (bool*)0, false, false)->getBool();
            sp.setSavable(false);
            sp.signal_changed().connect(sigc::hide(
               sigc::bind(sigc::bind(sigc::bind(sigc::mem_fun(this, &GxMachine::plugin_preset_list_set_on_idle), i->name), false),pluginlist_lookup_plugin("seq")->get_pdef())));
        }
    }

#ifndef NDEBUG
    // ------ time measurement (debug) ------
    gx_system::add_time_measurement();
#endif
    lock_rt_memory();

    engine.controller_map.signal_new_program().connect(
	sigc::mem_fun(this, &GxMachine::do_program_change));
    engine.controller_map.signal_new_mute_state().connect(
	sigc::mem_fun(this, &GxMachine::set_mute_state));
    engine.controller_map.signal_new_bank().connect(
	sigc::mem_fun(this, &GxMachine::do_bank_change));
    pmap["ui.live_play_switcher"].signal_changed_bool().connect(
	sigc::mem_fun(this, &GxMachine::edge_toggle_tuner));
    switch_bank = settings.get_current_bank();
    pmap["engine.next_preset"].signal_changed_bool().connect(
	sigc::mem_fun(this, &GxMachine::process_next_preset_switch));
    pmap["engine.previus_preset"].signal_changed_bool().connect(
	sigc::mem_fun(this, &GxMachine::process_previus_preset_switch));
    engine.controller_map.signal_trigger_midi_feedback().connect(
        sigc::mem_fun(this, &GxMachine::midi_feedback));
    engine.tuner.signal_freq_changed().connect(
        sigc::mem_fun(this, &GxMachine::on_tuner_freq_changed));
}

GxMachine::~GxMachine() {
    stop_socket();
    unlock_rt_memory();
#ifndef NDEBUG
    if (options.dump_parameter) {
	pmap.dump("json");
    }
#endif
}

void GxMachine::insert_param(Glib::ustring group, Glib::ustring name) {
    
    Glib::ustring tb = "switch to preset " + name;
    Glib::ustring id = group + "." + name;
    BoolParameter& sp = pmap.reg_par(
      id, tb, (bool*)0, false, false)->getBool();
    sp.setSavable(false);
    sp.signal_changed().connect(sigc::hide(
      sigc::bind(sigc::bind(sigc::bind(sigc::mem_fun(this, &GxMachine::plugin_preset_list_set_on_idle), name), false),pluginlist_lookup_plugin("seq")->get_pdef())));
}

void GxMachine::edge_toggle_tuner(bool v) {
    if (v) {
	tuner_switcher.toggle(engine.tuner.used_for_display());
    }
}

void GxMachine::next_preset_switch() {
    gx_system::PresetFileGui *f= get_current_bank_file();
    int idx = f->get_index(get_current_name());
    if (idx+1 < f->size()) load_preset(f, f->get_name(idx+1));
    else load_preset(f, f->get_name(0));
}

void GxMachine::previus_preset_switch() {
    gx_system::PresetFileGui *f= get_current_bank_file();
    int idx = f->get_index(get_current_name());
    if (idx-1 > -1) load_preset(f, f->get_name(idx-1));
    else load_preset(f, f->get_name(f->size()-1));
}

void GxMachine::process_next_preset_switch(bool s) {
    if(s) {
        Glib::signal_idle().connect_once(
          sigc::mem_fun(this, &GxMachine::next_preset_switch));
        set_parameter_value("engine.next_preset",false);
    }
}

void GxMachine::process_previus_preset_switch(bool s) {
    if(s) {
        Glib::signal_idle().connect_once(
          sigc::mem_fun(this, &GxMachine::previus_preset_switch));
        set_parameter_value("engine.previus_preset",false);
    }
}

void GxMachine::do_program_change(int pgm) {
    Glib::ustring bank = settings.get_current_bank();
    if ((bank != switch_bank) && !switch_bank.empty()) {
        bank = switch_bank;
	}
    bool in_preset = !bank.empty();
    gx_system::PresetFile *f;
    if (in_preset) {
        f = settings.banks.get_file(bank);
        in_preset = pgm < f->size();
    }
    if (in_preset) {
        settings.load_preset(f, f->get_name(pgm));
        set_parameter_value("system.current_bank",bank);
	if (engine.get_state() == gx_engine::kEngineBypass) {
	    engine.set_state(gx_engine::kEngineOn);
	}
    } // do nothing when bank/preset is out of range
    // else if (engine.get_state() == gx_engine::kEngineOn) {
	// engine.set_state(gx_engine::kEngineBypass);
    //}
}

void GxMachine::reset_switch_bank() {
	switch_bank = settings.get_current_bank();
}

void GxMachine::do_bank_change(int pgm) {
	if (!get_bank_name(pgm).empty()) {
		switch_bank = get_bank_name(pgm);
		Glib::signal_timeout().connect_once(
		    sigc::mem_fun(this,&GxMachine::reset_switch_bank), 50);
	} else {
		switch_bank = settings.get_current_bank();
	}
}

void GxMachine::set_mute_state(int mute) {
	if (mute == 0) {
		engine.set_state(gx_engine::kEngineOn);
	} else  {
		engine.set_state(gx_engine::kEngineOff);
	}
}

void GxMachine::set_state(GxEngineState state) {
    engine.set_state(state);
}

GxEngineState GxMachine::get_state() {
    return engine.get_state();
}

void GxMachine::load_ladspalist(std::vector<std::string>& old_not_found, ladspa::LadspaPluginList& pluginlist) {
    pluginlist.load(options, old_not_found);
}

void GxMachine::save_ladspalist(ladspa::LadspaPluginList& pluginlist) {
    pluginlist.save(options);
}

void GxMachine::commit_ladspa_changes() {
    if (sock) {
	sock->ladspaloader_update_plugins(0, 0);
    } else {
	engine.ladspaloader_update_plugins();
    }
}

#ifdef GUITARIX_AS_PLUGIN
void GxMachine::timerUpdate() 
{
	if (engine.get_rack_changed())
		if (!engine.check_module_lists())
			engine.clear_rack_changed();
	engine.signal_timeout().emit();
}
#endif
sigc::signal<void,Plugin*,PluginChange::pc>& GxMachine::signal_plugin_changed() {
    return engine.signal_plugin_changed();
}

Plugin *GxMachine::pluginlist_lookup_plugin(const std::string& id) const {
    return engine.pluginlist.lookup_plugin(id);
}

void GxMachine::pluginlist_append_rack(UiBuilderBase& ui) {
    engine.pluginlist.append_rack(ui);
}

float GxMachine::get_tuner_freq() {
    return engine.tuner.get_freq();
}

float GxMachine::get_tuner_note() {
    return engine.tuner.get_note();
}

void GxMachine::set_oscilloscope_mul_buffer(int a) {
    engine.oscilloscope.set_mul_buffer(a, jack.get_jack_bs());
}

int GxMachine::get_oscilloscope_mul_buffer() {
    return engine.oscilloscope.get_mul_buffer();
}

gx_system::CmdlineOptions& GxMachine::get_options() const {
    return options;
}

void GxMachine::exit_handler(bool otherthread) {
    if (!otherthread) {
	delete sock;
	sock = 0;
    }
}

void GxMachine::stop_socket() {
#ifdef HAVE_AVAHI
    delete avahi_service;
    avahi_service = 0;
#endif
    delete sock;
    sock = 0;
}

void GxMachine::start_socket(sigc::slot<void> quit_mainloop, const Glib::ustring& host, int port) {
    if (sock) {
	return;
    }
    sock = new GxService(settings, jack, tuner_switcher, quit_mainloop, host, &port);
    sock->start();
    GxExit::get_instance().signal_exit().connect(
	sigc::mem_fun(*this, &GxMachine::exit_handler));
#ifdef HAVE_AVAHI
    if (port > 0) {
	std::string name = "Guitarix";
	if (jack.get_default_instancename() != jack.get_instancename()) {
	    name += ": " + jack.get_instancename();
	}
	avahi_service = new AvahiService;
	avahi_service->register_service(name, port);
    }
#endif
}

sigc::signal<void,const Glib::ustring&,const Glib::ustring&>& GxMachine::tuner_switcher_signal_display() {
    return tuner_switcher.signal_display();
}

sigc::signal<void,TunerSwitcher::SwitcherState>& GxMachine::tuner_switcher_signal_set_state() {
    return tuner_switcher.signal_set_state();
}

sigc::signal<void, bool>& GxMachine::tuner_switcher_signal_selection_done() {
    return tuner_switcher.signal_selection_done();
}

sigc::signal<void,GxEngineState>& GxMachine::signal_state_change() {
    return engine.signal_state_change();
}

void GxMachine::tuner_used_for_display(bool on) {
    engine.tuner.used_for_display(on);
}

void GxMachine::tuner_used_by_midi(bool on) {
    if ((on && get_parameter("ui.racktuner").getBool().get_value()) || !on) {
        engine.tuner.used_by_midi(on);
    }
}

void GxMachine::tuner_switch(bool on) {
    if (!on && get_parameter("system.midiout_tuner").getBool().get_value()) {
        engine.tuner.used_by_midi(false);
    } else if (on && get_parameter("system.midiout_tuner").getBool().get_value()) {
        engine.tuner.used_by_midi(true);
    }
}

const std::vector<std::string>& GxMachine::get_rack_unit_order(PluginType type) {
    return settings.get_rack_unit_order(type == PLUGIN_TYPE_STEREO);
}

const std::vector<Glib::ustring>& GxMachine::get_file_list(const std::string& id) {
    return engine.get_file_list_by_id(id);
}

sigc::signal<void,bool>& GxMachine::signal_rack_unit_order_changed() {
    return settings.signal_rack_unit_order_changed();
}

void GxMachine::remove_rack_unit(const std::string& unit, PluginType type) {
    if (!settings.remove_rack_unit(unit, type == PLUGIN_TYPE_STEREO)) {
	return;
    }
    settings.signal_rack_unit_order_changed()(type == PLUGIN_TYPE_STEREO);
}

void GxMachine::insert_rack_unit(const std::string& unit, const std::string& before, PluginType type) {
    settings.insert_rack_unit(unit, before, type == PLUGIN_TYPE_STEREO);
    settings.signal_rack_unit_order_changed()(type == PLUGIN_TYPE_STEREO);
}

// tuner_switcher
bool GxMachine::get_tuner_switcher_active() {
    return tuner_switcher.get_active();
}

void GxMachine::tuner_switcher_activate(bool v) {
    tuner_switcher.activate(v);
}

void GxMachine::tuner_switcher_deactivate() {
    tuner_switcher.deactivate();
}

void GxMachine::tuner_switcher_toggle(bool v) {
    tuner_switcher.toggle(v);
}


void GxMachine::on_tuner_freq_changed() {
#ifdef USE_MIDI_CC_OUT
    if (get_parameter("system.midiout_tuner").getBool().get_value()) {
        float fnote = engine.tuner.get_note();
        if (fnote < 999.0) {
            //float tet = get_parameter("racktuner.temperament").getFloat().get_value();
            int note = static_cast<int>(round(fnote));
            uint8_t midi_note = static_cast<uint8_t>(note+69);
            uint8_t vel = static_cast<uint8_t>(((fnote - note) * 127) +63);

            msend_midi_cc(0x90, midi_note,vel, 3);
        } else {
            msend_midi_cc(0xB0, 123, 0, 3);
        }
    }
#endif
}


// preset
bool GxMachine::setting_is_preset() {
    return settings.setting_is_preset();
}


const Glib::ustring& GxMachine::get_current_bank() {
    return settings.get_current_bank();
}

gx_system::PresetFileGui *GxMachine::get_current_bank_file() {
    return settings.get_current_bank_file()->get_guiwrapper();
}

const Glib::ustring& GxMachine::get_current_name() {
    return settings.get_current_name();
}

gx_system::PresetFileGui* GxMachine::get_bank_file(const Glib::ustring& bank) const {
    return settings.banks.get_file(bank)->get_guiwrapper();
}

Glib::ustring GxMachine::get_bank_name(int n) {
    return settings.banks.get_name(n);
}

bool GxMachine::msend_midi_cc(int cc, int pgn, int bgn, int num) {
#ifndef GUITARIX_AS_PLUGIN
	return jack.send_midi_cc(cc, pgn, bgn, num);
#else
    return false;
#endif
}

void GxMachine::load_preset(gx_system::PresetFileGui *pf, const Glib::ustring& name) {
    settings.load_preset(pf, name);
#ifdef USE_MIDI_CC_OUT
    int n = get_bank_index(get_current_bank());
    bool cc_ok = true;
    if (get_bank_index(pf->get_name()) != n) {
        cc_ok = msend_midi_cc(0xB0, 32, get_bank_index(pf->get_name()),3);
    }
    if (cc_ok) { // don't send program change if bank switch failed
        msend_midi_cc(0xC0, pf->get_index(name),0,2);
    }
#endif
}

void GxMachine::loadstate() {
    settings.loadstate();
}

int GxMachine::bank_size() {
    return settings.banks.size();
}

int GxMachine::get_bank_index(const Glib::ustring& bank) {
    return settings.banks.get_index(bank);
}

void GxMachine::create_default_scratch_preset() {
    settings.create_default_scratch_preset();
}

void GxMachine::set_statefilename(const std::string& fn) {
    settings.set_statefilename(fn);
}

void GxMachine::save_to_state(bool preserve_preset) {
    settings.save_to_state(preserve_preset);
}

void GxMachine::plugin_preset_list_load(const PluginDef *pdef, gx_preset::UnitPresetList &presetnames) {
    settings.plugin_preset_list_load(pdef, presetnames);
}

void GxMachine::plugin_preset_list_set(const PluginDef *pdef, bool factory, const Glib::ustring& name) {
    settings.plugin_preset_list_set(pdef, factory, name);
}

void GxMachine::plugin_preset_list_sync_set(const PluginDef *pdef, bool factory, const Glib::ustring& name) {
    settings.plugin_preset_list_sync_set(pdef, factory, name);
}

void GxMachine::plugin_preset_list_set_on_idle(const PluginDef *pdef, bool factory, const Glib::ustring& name) {
    Glib::signal_idle().connect_once(
      sigc::bind(sigc::bind(sigc::bind(sigc::mem_fun(this, &GxMachine::plugin_preset_list_sync_set),name),factory),pdef));

}

void GxMachine::plugin_preset_list_save(const PluginDef *pdef, const Glib::ustring& name) {
    settings.plugin_preset_list_save(pdef, name);
}

void GxMachine::plugin_preset_list_remove(const PluginDef *pdef, const Glib::ustring& name) {
    settings.plugin_preset_list_remove(pdef, name);
}

void GxMachine::disable_autosave(bool v) {
    settings.disable_autosave(v);
}

void GxMachine::disable_save_on_exit(bool v) {
    settings.disable_save_on_exit(v);
}

sigc::signal<void>& GxMachine::signal_selection_changed() {
    return settings.signal_selection_changed();
}

sigc::signal<void>& GxMachine::signal_presetlist_changed() {
    return settings.signal_presetlist_changed();
}

gx_system::PresetFileGui* GxMachine::bank_insert_uri(const Glib::ustring& uri, bool move, int position) {
    gx_system::PresetFile *f = settings.bank_insert_uri(uri, move, position);
    if (f) {
	return f->get_guiwrapper();
    } else {
	return 0;
    }
}

gx_system::PresetFileGui *GxMachine::bank_insert_new(const Glib::ustring& name) {
    gx_system::PresetFile *f = settings.bank_insert_new(name);
    if (f) {
	return f->get_guiwrapper();
    } else {
	return 0;
    }
}

bool GxMachine::rename_bank(const Glib::ustring& oldname, Glib::ustring& newname) {
    return settings.rename_bank(oldname, newname);
}

bool GxMachine::rename_preset(gx_system::PresetFileGui& pf, const Glib::ustring& oldname, const Glib::ustring& newname) {
    return settings.rename_preset(pf, oldname, newname);
}

void GxMachine::bank_reorder(const std::vector<Glib::ustring>& neworder) {
    settings.banks.reorder(neworder);
}

void GxMachine::reorder_preset(gx_system::PresetFileGui& pf, const std::vector<Glib::ustring>& neworder) {
    settings.reorder_preset(pf, neworder);
}

bool GxMachine::bank_check_reparse() {
    return settings.banks.check_reparse();
}

void GxMachine::erase_preset(gx_system::PresetFileGui& pf, const Glib::ustring& name) {
    settings.erase_preset(pf, name);
}

void GxMachine::bank_set_flag(gx_system::PresetFileGui *pf, int flag, bool v) {
    static_cast<gx_system::PresetFile*>(pf)->set_flag(flag, v);
    settings.banks.save();
    signal_presetlist_changed()();
}

std::string GxMachine::bank_get_filename(const Glib::ustring& bank) {
    return settings.banks.get_file(bank)->get_filename();
}

void GxMachine::bank_drag_begin() {
}

gx_system::PresetFileGui *GxMachine::bank_get_file(const Glib::ustring& bank) const {
    return settings.banks.get_file(bank)->get_guiwrapper();
}

bank_iterator GxMachine::bank_begin() {
    return bank_iterator(settings.banks.begin());
}

bank_iterator GxMachine::bank_end() {
    return bank_iterator(settings.banks.end());
}

void GxMachine::pf_append(gx_system::PresetFileGui& pf, const Glib::ustring& src, gx_system::PresetFileGui& pftgt, const Glib::ustring& name) {
    settings.append(pf, src, pftgt, name);
}

void GxMachine::pf_insert_before(gx_system::PresetFileGui& pf, const Glib::ustring& src, gx_system::PresetFileGui& pftgt, const Glib::ustring& pos, const Glib::ustring& name) {
    settings.insert_before(pf, src, pftgt, pos, name);
}

void GxMachine::pf_insert_after(gx_system::PresetFileGui& pf, const Glib::ustring& src, gx_system::PresetFileGui& pftgt, const Glib::ustring& pos, const Glib::ustring& name) {
    settings.insert_after(pf, src, pftgt, pos, name);
}

bool GxMachine::convert_preset(gx_system::PresetFileGui& pf) {
    return settings.convert_preset(pf);
}

bool GxMachine::bank_remove(const Glib::ustring& bank) {
    return settings.remove_bank(bank);
}

void GxMachine::bank_save() {
    settings.banks.save();
}

void GxMachine::pf_save(gx_system::PresetFileGui& pf, const Glib::ustring& name) {
    settings.save(pf, name);
}


// jack
gx_jack::GxJack *GxMachine::get_jack() {
    return &jack;
}

void GxMachine::set_jack_insert(bool v) {
    return jack.set_jack_insert(v);
}

// pmap
Parameter& GxMachine::get_parameter(const char *p) {
    return pmap[p];
}

Parameter& GxMachine::get_parameter(const std::string& id) {
    return pmap[id];
}

void GxMachine::set_init_values() {
    pmap.set_init_values();
}

bool GxMachine::update_parameter() {
    for (output_listen_map::const_iterator i = update_map.cbegin(); i != update_map.cend(); ++i) {
	Parameter& p = pmap[i->first];
	if (p.isMaxlevel()) {
	    float*f = p.getFloat().value;
	    if (sock) {
		*f = sock->update_maxlevel(i->first, true);
		}
	    p.trigger_changed();
	    *f = 0.0;
	} else {
	    p.trigger_changed();
	}
    }
    return true;
}

bool GxMachine::parameter_hasId(const char *p) {
    return pmap.hasId(p);
}

bool GxMachine::parameter_hasId(const std::string& id) {
    return pmap.hasId(id);
}

void GxMachine::reset_unit(const PluginDef *pdef) const {
    pmap.reset_unit(pdef);
}

bool GxMachine::parameter_unit_has_std_values(const PluginDef *pdef) const {
    return pmap.unit_has_std_values(pdef);
}

void GxMachine::set_parameter_value(const std::string& id, int value) {
#ifdef USE_MIDI_CC_OUT
    if (options.system_midiout) {
        const gx_engine::MidiController *pctrl;
        IntParameter& p = get_parameter(id).getInt();
        if (p.get_value() != value) {
            int nctl = midi_param2controller(p, &pctrl);
            if (nctl > -1 && nctl < 128) {
                int state = int(((float(value) - p.getLowerAsFloat()) /
                    (p.getUpperAsFloat() - p.getLowerAsFloat())) * 127.0);
                msend_midi_cc(0xB0, nctl, state, 3);
                if (pctrl->toggle_behaviour() != Parameter::toggle_type::OnOff) {
                    engine.controller_map.set_last_midi_control_value(nctl, state);
                } else {
                    engine.controller_map.set_last_midi_control_value(nctl, p.get_value()*127);
                }
            }
        }
    }
#endif
    pmap[id].getInt().set(value);
}

void GxMachine::set_parameter_value(const std::string& id, bool value) {
#ifdef USE_MIDI_CC_OUT
    if (options.system_midiout) {
        const gx_engine::MidiController *pctrl;
        BoolParameter& p = get_parameter(id).getBool();
        if (p.get_value() != value) {
            int nctl = midi_param2controller(p, &pctrl);
            if (nctl > -1 && nctl < 128) {
                int state = int(value * 127);
                msend_midi_cc(0xB0, nctl,state, 3);
                if (pctrl->toggle_behaviour() != Parameter::toggle_type::OnOff) {
                    engine.controller_map.set_last_midi_control_value(nctl, state);
                } else {
                    engine.controller_map.set_last_midi_control_value(nctl, p.get_value()*127);
                }
            }
        }
    }
#endif
    pmap[id].getBool().set(value);
}

void GxMachine::set_parameter_value(const std::string& id, float value) {
#ifdef USE_MIDI_CC_OUT
    if (options.system_midiout) {
        const gx_engine::MidiController *pctrl;
        FloatParameter& p = get_parameter(id).getFloat();
        if ( std::fabs(p.get_value() - value) > 0.00001) {
            int nctl = midi_param2controller(p, &pctrl);
            if (nctl > -1 && nctl < 128) {
                int state = int(((float(value) - p.getLowerAsFloat()) /
                    (p.getUpperAsFloat() - p.getLowerAsFloat())) * 127.0);
                msend_midi_cc(0xB0, nctl, state, 3);
               // if (pctrl->toggle_behaviour() != Parameter::toggle_type::OnOff) {
               //     engine.controller_map.set_last_midi_control_value(nctl, state);
               // } else {
               //      engine.controller_map.set_last_midi_control_value(nctl, p.get_value()*127);
               // }
            }
        }
    }
#endif
    pmap[id].getFloat().set(value);
}

void GxMachine::set_parameter_value(const std::string& id, const std::string& value) {
    pmap[id].getString().set(value);
}

int GxMachine::_get_parameter_value_int(const std::string& id) {
    return pmap[id].getInt().get_value();
}

int GxMachine::_get_parameter_value_bool(const std::string& id) {
    return pmap[id].getBool().get_value();
}

float GxMachine::_get_parameter_value_float(const std::string& id) {
    return pmap[id].getFloat().get_value();
}

std::string GxMachine::_get_parameter_value_string(const std::string& id) {
    return pmap[id].getString().get_value();
}

sigc::signal<void, int>& GxMachine::_signal_parameter_value_int(const std::string& id) {
    return pmap[id].signal_changed_int();
}

sigc::signal<void, bool>& GxMachine::_signal_parameter_value_bool(const std::string& id) {
    return pmap[id].signal_changed_bool();
}

sigc::signal<void, float>& GxMachine::_signal_parameter_value_float(const std::string& id) {
    return pmap[id].signal_changed_float();
}

// MidiControllerList
bool GxMachine::midi_get_config_mode(int *ctl) {
    if (engine.controller_map.get_config_mode()) {
	*ctl = engine.controller_map.get_current_control();
	return true;
    }
    return false;
}

void GxMachine::midi_set_config_mode(bool v, int ctl) {
    engine.controller_map.set_config_mode(v, ctl);
}

sigc::signal<void>& GxMachine::signal_midi_changed() {
    return engine.controller_map.signal_changed();
}

sigc::signal<void, int, int>& GxMachine::signal_midi_value_changed() {
    return engine.controller_map.signal_midi_value_changed();
}

void GxMachine::request_midi_value_update() {
    engine.controller_map.request_midi_value_update();
}

int GxMachine::midi_size() {
    return engine.controller_map.size();
}

midi_controller_list& GxMachine::midi_get(int n) {
    return engine.controller_map[n];
}

void GxMachine::midi_deleteParameter(Parameter& param) {
    engine.controller_map.deleteParameter(param);
}

void GxMachine::midi_set_current_control(int v) {
    engine.controller_map.set_current_control(v);
}

void GxMachine::midi_modifyCurrent(Parameter& param, float lower, float upper,
                                   bool toggle, int toggle_behaviour) {
    engine.controller_map.modifyCurrent(param, lower, upper, toggle, toggle_behaviour);
}

int GxMachine::midi_param2controller(Parameter& param, const MidiController** p) {
    return engine.controller_map.param2controller(param, p);
}

void GxMachine::set_midi_channel(int s) {
    return engine.controller_map.set_midi_channel(s);
}

void GxMachine::midi_feedback(int c, int v) {
#ifdef USE_MIDI_CC_OUT
    if (options.system_midiout) {
        // Don't send midi feedback for bpm / jack_transport and not on/off events
        if ( c !=22 && c != 24 && c < 128) {
            msend_midi_cc(0xB0, c,v, 3);
        }
    }
#endif
}

bool GxMachine::get_midi_feedback() {
    return options.system_midiout;
}

void GxMachine::set_midi_feedback(int v) {
    options.system_midiout = v;
}

// Convolver

void GxMachine::on_impresp(const std::string& path) {
    gx_system::IRFileListing l(path);
    impresp_list(path, l.get_listing());
}

void GxMachine::reload_impresp_list(const std::string& path) {
    Glib::signal_idle().connect_once(
	sigc::bind(
	    sigc::mem_fun(this, &GxMachine::on_impresp), path));
}

void GxMachine::load_impresp_dirs(std::vector<gx_system::FileName>& dirs) {
    assert(false);
}

bool GxMachine::read_audio(const std::string& filename, unsigned int *audio_size, int *audio_chan,
			   int *audio_type, int *audio_form, int *audio_rate, float **buffer) {
    return gx_engine::read_audio(filename, audio_size, audio_chan, audio_type, audio_form, audio_rate, buffer);
}


} // namespace gx_engine
