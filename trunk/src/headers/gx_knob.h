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

enum class Label { above, below };

struct KnobSpec {
    const char *label;
    const char *id;
    const char *switch_id;
    float default_value;
};

struct Color {
    double red;
    double green;
    double blue;
};

class ParameterKnob: public sigc::trackable {
public:
    ParameterKnob(gx_engine::GxMachineBase& machine, const KnobSpec& spec,
                  const Cairo::RefPtr<Cairo::ImageSurface>& frames, const Color& ink,
                  Label label_side);

    void place(double x, double y, double radius);
    void draw(const Cairo::RefPtr<Cairo::Context>& cr, bool dragged) const;
    bool contains(double x, double y) const;
    bool label_contains(double x, double y) const;
    void toggle_module();
    void set_available(bool v);
    void set_ink(const Color& color) { ink = color; }
    void set_frames(const Cairo::RefPtr<Cairo::ImageSurface>& art) { frames = art; }
    void set_visible(bool v) { visible = v; }
    void reset();
    double position() const;
    void set_position(double position);

    sigc::signal<void>& signal_changed() { return changed; }

private:
    gx_engine::GxMachineBase& machine;
    const KnobSpec spec;
    Cairo::RefPtr<Cairo::ImageSurface> frames;
    Color ink;
    const Label label_side;
    bool visible;
    double center_x;
    double center_y;
    double radius;
    bool available;
    sigc::signal<void> changed;

    bool is_module_on() const;
    bool is_enabled() const;
    void draw_dots(const Cairo::RefPtr<Cairo::Context>& cr, double alpha) const;
    void draw_frame(const Cairo::RefPtr<Cairo::Context>& cr) const;
    void emit_changed();
};

class KnobDrag {
public:
    bool press(ParameterKnob& knob, const GdkEventButton& event);
    bool motion(const GdkEventMotion& event);
    void release() { dragged = nullptr; }
    bool is_dragging(const ParameterKnob& knob) const { return dragged == &knob; }

    static bool scroll(ParameterKnob& knob, const GdkEventScroll& event);

private:
    ParameterKnob *dragged = nullptr;
    double last_y = 0;
    double position = 0;
};

Cairo::RefPtr<Cairo::ImageSurface> load_art(gx_engine::GxMachineBase& machine,
                                            const std::string& name);

void centered_text(const Cairo::RefPtr<Cairo::Context>& cr,
                   const std::string& text, double x, double y, double size);

} // namespace gx_studio
