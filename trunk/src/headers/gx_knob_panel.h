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

#include <memory>
#include <vector>

#include "gx_amp_design.h"

namespace gx_studio {

class KnobPanel: public Gtk::DrawingArea {
protected:
    KnobPanel(gx_engine::GxMachineBase& machine, const std::string& knob_art,
              const Color& ink, Label label_side);

    gx_engine::GxMachineBase& machine;

    ParameterKnob& add_knob(const KnobSpec& spec, double x, double y, double radius);
    void set_canvas(double width, double height);
    void refresh();
    void set_look(const std::string& knob_art, const Color& color);

    virtual void draw_background(const Cairo::RefPtr<Cairo::Context>& cr) {}
    virtual bool on_canvas_click(double x, double y) { return false; }

private:
    Color ink;
    const Label label_side;
    Cairo::RefPtr<Cairo::ImageSurface> knob_frames;
    std::vector<std::unique_ptr<ParameterKnob>> knobs;
    KnobDrag drag;
    double canvas_width;
    double canvas_height;
    double scale;
    double offset_x;
    double offset_y;

    void to_canvas(double& x, double& y) const;
    ParameterKnob *knob_at(double x, double y);

    bool on_draw(const Cairo::RefPtr<Cairo::Context>& cr) override;
    bool on_button_press_event(GdkEventButton *event) override;
    bool on_button_release_event(GdkEventButton *event) override;
    bool on_motion_notify_event(GdkEventMotion *event) override;
    bool on_scroll_event(GdkEventScroll *event) override;
};

class AmpStack: public KnobPanel {
public:
    explicit AmpStack(gx_engine::GxMachineBase& machine);

private:
    Cairo::RefPtr<Cairo::ImageSurface> head;
    Cairo::RefPtr<Cairo::ImageSurface> front;
    Cairo::RefPtr<Cairo::ImageSurface> speakers;
    std::vector<ParameterKnob*> head_knobs;

    void show_design();
    void show_cabinet();
    void show_gain_availability();
    void follow_gain();
    void follow_output();
    bool is_bright() const;
    void draw_bright_switch(const Cairo::RefPtr<Cairo::Context>& cr) const;
    std::vector<const char*> power_switches() const;
    bool is_powered() const;
    void toggle_power();
    void draw_background(const Cairo::RefPtr<Cairo::Context>& cr) override;
    void draw_lamp(const Cairo::RefPtr<Cairo::Context>& cr) const;
    bool on_canvas_click(double x, double y) override;
};

class TopKnob: public KnobPanel {
public:
    TopKnob(gx_engine::GxMachineBase& machine, const KnobSpec& spec);
};

} // namespace gx_studio
