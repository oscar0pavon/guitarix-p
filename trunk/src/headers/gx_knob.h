#pragma once

#include <gtkmm.h>
#include <string>

namespace gx_engine { class GxMachineBase; }

namespace gx_studio {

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
                  const Cairo::RefPtr<Cairo::ImageSurface>& frames, const Color& ink);

    void place(double x, double y, double radius);
    void draw(const Cairo::RefPtr<Cairo::Context>& cr, bool dragged) const;
    bool contains(double x, double y) const;
    bool label_contains(double x, double y) const;
    void toggle_module();
    void reset();
    double position() const;
    void set_position(double position);

    sigc::signal<void>& signal_changed() { return changed; }

private:
    gx_engine::GxMachineBase& machine;
    const KnobSpec spec;
    const Cairo::RefPtr<Cairo::ImageSurface> frames;
    const Color ink;
    double center_x;
    double center_y;
    double radius;
    sigc::signal<void> changed;

    bool is_enabled() const;
    void draw_ticks(const Cairo::RefPtr<Cairo::Context>& cr, double alpha) const;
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
