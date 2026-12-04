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

#ifndef GX_PENGINE_WINDOW_H
#define GX_PENGINE_WINDOW_H

#include <atomic>
#include <mutex>
#include <thread>

#include <glibmm/dispatcher.h>

#include "gx_gigs.h"
#include "gx_window.h"

// The engine side of the pengine window, which runs on a thread of its own.
// Only the GTK main loop touches the machine.
class PengineWindow: public sigc::trackable {
private:
    gx_engine::GxMachineBase& machine;
    Glib::Dispatcher requested;
    std::atomic<float> turns[GX_KNOB_COUNT];
    std::atomic<bool> resets[GX_KNOB_COUNT];
    std::atomic<bool> toggles[GX_KNOB_COUNT];
    std::atomic<bool> mute_requested;
    std::atomic<int> option_steps[GX_OPTIONS_MAX];
    std::atomic<bool> power_requested;
    std::atomic<bool> bright_requested;
    float meter_db[GX_METERS];
    int clip_hold[GX_METERS];
    std::atomic<int> selected;
    std::atomic<int> selected_cab;
    gx_studio::Gigs gigs;
    std::mutex gig_mutex;
    std::string gig_to_load;
    std::string gig_to_save;
    sigc::signal<void> closed;
    sigc::signal<void> failed;
    sigc::signal<void> classic_requested;
    Glib::Dispatcher ended;
    Glib::Dispatcher classic_pressed;
    std::atomic<bool> closing;
    std::atomic<bool> load_failed;
    std::string picked;
    // what the file list shows
    int browsing;
    std::string folder;
    std::thread thread;

    static void turn(void *context, GxKnobName knob, float position);
    static void reset(void *context, GxKnobName knob);
    static void select(void *context, int amp);
    static void select_cab(void *context, int cab);
    static void load_gig(void *context, const char *name);
    static void toggle(void *context, GxKnobName knob);
    static void mute(void *context);
    static void choose(void *context, int option, int step);
    static void pick(void *context, const char *name);
    void browse(int option, const std::string& start);
    void show_files(const std::string& problem = "");
    void open_picked(const std::string& name);
    void finish_picked(const std::string& name, bool loaded);
    void check_capture(const std::string& name, const std::string& path);
    static void power(void *context);
    static void bright(void *context);
    static void classic(void *context);
    void on_ended();
    void apply_option(int option, int step);
    bool show_options();
    void show_switches();
    void show_meter(float amplitude, GxMeter meter);
    void show_state();
    static void save_gig(void *context, const char *name);
    void show_gigs();
    void apply_requests();
    void set_position(GxKnobName knob, float position);
    void set_value(GxKnobName knob, float value);
    void show(GxKnobName knob);
    bool is_enabled(GxKnobName knob) const;
    void enable_knobs();
    void show_amp();
    void show_cab();
    void close();

public:
    explicit PengineWindow(gx_engine::GxMachineBase& machine);
    ~PengineWindow();

    // the user closed it
    sigc::signal<void>& signal_closed() { return closed; }
    // it could not load its files and is gone
    sigc::signal<void>& signal_failed() { return failed; }
    // the classic window was asked for
    sigc::signal<void>& signal_classic() { return classic_requested; }
};

#endif // GX_PENGINE_WINDOW_H
