#pragma once

#include <memory>
#include <vector>

#include "gx_knob.h"

namespace gx_studio {

class KnobPanel: public Gtk::DrawingArea {
protected:
    KnobPanel(gx_engine::GxMachineBase& machine, const Color& ink);

    gx_engine::GxMachineBase& machine;

    ParameterKnob& add_knob(const KnobSpec& spec, double x, double y, double radius);
    void set_canvas(double width, double height);
    void refresh();

    virtual void draw_background(const Cairo::RefPtr<Cairo::Context>& cr) {}
    virtual bool on_canvas_click(double x, double y) { return false; }

private:
    const Color ink;
    const Cairo::RefPtr<Cairo::ImageSurface> knob_frames;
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
    const Cairo::RefPtr<Cairo::ImageSurface> artwork;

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
