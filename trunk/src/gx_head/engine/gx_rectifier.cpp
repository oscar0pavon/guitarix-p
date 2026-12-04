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

/*
 * The two channel Mesa Boogie Dual Rectifier: five triode stages, the last a
 * cathode follower, a tone stack per channel and a push pull power amp. The
 * modes close the switches of the amp's own switching table.
 */

#include <algorithm>
#include <cmath>
#include <cstring>

#include <glibmm/i18n.h>

#include "gx_rectifier.h"

namespace gx_engine {

namespace {

using gx_circuit::ground;
using gx_circuit::input;

const int curve_size = 6001;

const double supply_input = 402;
const double supply_second = 406;
const double supply_driver = 422;
const double fourth_plate_resistor = 220e3;
const double follower_resistor = 100e3;
const double follower_source = 50e3;
const double grid_conduction_resistance = 2500;
const double miller = 100e-12;
const double target_rate = 380000;

const double power_gain = 23;
const double power_swing = 30;
const double output_scale = 0.5;

// from the supply page: 460 V, and about 0.22 A more at full output than at rest
const double high_voltage = 460;
const double extra_current = 0.22;
const double diode_resistance = 60;
const double tube_resistance = 210;
const double reservoir = 140e-6;
const double tube_rectifier_idle = 0.93;
const double spongy_voltage = 0.85;

// a closed 4x12 on pentodes without feedback, an estimate
const double resonance_frequency = 100;
const double resonance_q = 1.2;
const double resonance_rise = 6;
const double inductance_frequency = 2500;
const double inductance_rise = 5;

enum Mode { orange_clean, orange_normal, orange_modern, red_normal, red_vintage, mode_count };

const value_pair mode_names[] = {
    {"orange_clean", N_("Orange Clean")},
    {"orange_normal", N_("Orange Normal")},
    {"orange_modern", N_("Orange Modern")},
    {"red_normal", N_("Red Normal")},
    {"red_vintage", N_("Red Vintage")},
    {0, 0}
};

const value_pair rectifier_names[] = {
    {"diodes", N_("Silicon diodes")},
    {"tubes", N_("Tube rectifier")},
    {0, 0}
};

const value_pair variac_names[] = {
    {"bold", N_("Bold")},
    {"spongy", N_("Spongy")},
    {0, 0}
};

struct Switches {
    bool red;
    bool cathode_capacitors;       // LDR3 and LDR10
    bool input_pad;                // LDR4
    bool treble_rolloff;           // LDR7
    bool master_bypass;            // LDR16
    double feedback_resistor;      // LDR19 and LDR20, 0: no feedback
};

const Switches switches[mode_count] = {
    {false, false, false, true,  true,  23.5e3},
    {false, true,  true,  true,  false, 47e3},
    {false, true,  true,  false, false, 0},
    {true,  true,  true,  false, false, 0},
    {true,  true,  true,  true,  false, 47e3},
};

double plate_current(double grid, double plate) {
    const double mu = 100, exponent = 1.4, kg1 = 1060, kp = 600, kvb = 300;
    if (plate <= 0) {
        return 0;
    }
    const double x = kp * (1 / mu + grid / std::sqrt(kvb + plate * plate));
    const double soft = x > 30 ? x : std::log1p(std::exp(x));
    return 2 * std::pow(plate / kp * soft, exponent) / kg1;
}

template<class F>
double solve_increasing(double low, double high, F f) {
    for (int i = 0; i < 50; ++i) {
        const double middle = 0.5 * (low + high);
        (f(middle) < 0 ? low : high) = middle;
    }
    return 0.5 * (low + high);
}

double follower_cathode(double grid) {
    return solve_increasing(0, supply_driver, [grid](double cathode) {
        double drive = grid - cathode;
        if (drive > 0) {
            drive *= grid_conduction_resistance / (follower_source + grid_conduction_resistance);
        }
        return cathode / follower_resistor - plate_current(drive, supply_driver - cathode);
    });
}

double audio_taper(double position) {
    return (std::pow(30.0, position) - 1) / 29;
}

// how much of a rise of the speaker's impedance the feedback leaves
double damped(double decibels, double loop_gain) {
    const double rise = std::pow(10.0, decibels / 20);
    return 20 * std::log10(rise * (1 + loop_gain) / (1 + loop_gain * rise));
}

} // namespace

void Biquad::set(double n0, double n1, double n2, double d0, double d1, double d2) {
    b0 = n0 / d0;
    b1 = n1 / d0;
    b2 = n2 / d0;
    a1 = d1 / d0;
    a2 = d2 / d0;
}

void Biquad::peak(double frequency, double q, double decibels, double sample_rate) {
    const double a = std::pow(10.0, decibels / 40);
    const double w = 2 * M_PI * frequency / sample_rate;
    const double alpha = std::sin(w) / (2 * q);
    set(1 + alpha * a, -2 * std::cos(w), 1 - alpha * a,
        1 + alpha / a, -2 * std::cos(w), 1 - alpha / a);
}

void Biquad::high_shelf(double frequency, double decibels, double sample_rate) {
    const double a = std::pow(10.0, decibels / 40);
    const double w = 2 * M_PI * frequency / sample_rate;
    const double c = std::cos(w);
    const double slope = std::sqrt(2 * a) * std::sin(w);
    set(a * ((a + 1) + (a - 1) * c + slope), -2 * a * ((a - 1) + (a + 1) * c),
        a * ((a + 1) + (a - 1) * c - slope),
        (a + 1) - (a - 1) * c + slope, 2 * ((a - 1) - (a + 1) * c),
        (a + 1) - (a - 1) * c - slope);
}

void Biquad::reset() {
    s1 = s2 = 0;
}

double Biquad::process(double in) {
    const double out = b0 * in + s1;
    s1 = b1 * in - a1 * out + s2;
    s2 = b2 * in - a2 * out;
    return out;
}

void PowerSupply::set(bool tube_rectifier, bool spongy, double sample_rate) {
    const double resistance = tube_rectifier ? tube_resistance : diode_resistance;
    idle = (tube_rectifier ? tube_rectifier_idle : 1) * (spongy ? spongy_voltage : 1);
    depth = resistance * extra_current / high_voltage;
    step = 1 / (sample_rate * resistance * reservoir);
}

void PowerSupply::reset() {
    drawn = 0;
}

double PowerSupply::voltage() const {
    return idle - depth * drawn;
}

void PowerSupply::load(double output) {
    drawn += (output - drawn) * step;
}

template<class F>
void Curve::build(double limit, F f) {
    range = limit;
    values.resize(curve_size);
    for (int i = 0; i < curve_size; ++i) {
        values[i] = f(-range + 2 * range * i / (curve_size - 1));
    }
}

double Curve::operator()(double x) const {
    const double position = (std::min(std::max(x, -range), range) + range) *
        (curve_size - 1) / (2 * range);
    const int index = std::min(static_cast<int>(position), curve_size - 2);
    return values[index] + (position - index) * (values[index + 1] - values[index]);
}

RectifierAmp::RectifierAmp()
    : PluginDef(), controls(), applied(), mode(), applied_mode(), rectifier(), applied_rectifier(),
      variac(), applied_variac(), rate(), factor(1) {
    version = PLUGINDEF_VERSION;
    id = "rectifier";
    name = N_("Rectifier Amp");
    shortname = "Rectifier";
    category = N_("Distortion");
    description = N_("Two channel Dual Rectifier with power amp");
    mono_audio = process;
    set_samplerate = init;
    clear_state = clear;
    register_params = regparam;
    PluginDef::load_ui = RectifierAmp::load_ui;

    for (int bypassed = 0; bypassed < 2; ++bypassed) {
        const double capacitor = bypassed ? 1e-6 : 0;
        input_stage[bypassed].build({supply_input, 220e3, 1.8e3, capacitor, 10e3});
        second_stage[bypassed].build({supply_second, 100e3, 1.8e3, capacitor, 470e3});
        fourth_stage[bypassed].build({supply_driver, fourth_plate_resistor, 1.8e3, capacitor, 220e3});
    }
    cold_clipper.build({supply_second, 100e3, 39e3, 0, 470e3});
    build_follower();
}

// coupled directly to the plate before it, whose voltage biases it
void RectifierAmp::build_follower() {
    const double plate = fourth_stage[1].idle_plate_voltage();
    const double idle = follower_cathode(plate);
    follower.build(250, [plate, idle](double in) {
        return follower_cathode(plate + in) - idle;
    });
}

void RectifierAmp::build_fixed() {
    const double rate_up = rate * factor;

    clipper_input.clear(3, 2);
    clipper_input.resistor(input, 0, 40e3);
    clipper_input.capacitor(0, 1, 22e-9);
    clipper_input.resistor(1, 2, 470e3);
    clipper_input.resistor(2, ground, 1e6);
    clipper_input.capacitor(2, ground, 10e-12);
    clipper_input.prepare(rate_up);

    fourth_input.clear(3, 2);
    fourth_input.resistor(input, 0, 90e3);
    fourth_input.capacitor(0, ground, 1e-9);
    fourth_input.capacitor(0, 1, 20e-9);
    fourth_input.resistor(1, ground, 330e3);
    fourth_input.resistor(1, 2, 220e3);
    fourth_input.capacitor(2, ground, miller);
    fourth_input.prepare(rate_up);

    inverter_input.clear(1, 0);
    inverter_input.capacitor(input, 0, 20e-9);
    inverter_input.resistor(0, ground, 1e6);
    inverter_input.prepare(rate_up);

    transformer.clear(1, 0);
    transformer.capacitor(input, 0, 4e-6);
    transformer.resistor(0, ground, 1e3);
    transformer.prepare(rate_up);
}

// from the first plate over the pad and the Gain pot to the second grid
void RectifierAmp::build_gain_network() {
    enum { coupled, top, wiper, grid, source, nodes };
    const double position = audio_taper(controls[pre]);

    gain_network.clear(nodes, grid);
    gain_network.resistor(input, source, 48e3);
    gain_network.capacitor(source, coupled, 20e-9);
    gain_network.resistor(coupled, ground, 2.2e6);
    gain_network.resistor(coupled, top, 2.2e6);
    gain_network.capacitor(coupled, top, 82e-12);
    if (switches[applied_mode].input_pad) {
        gain_network.resistor(coupled, top, 680e3);
        gain_network.capacitor(top, coupled, 2e-9);
    }
    gain_network.resistor(top, wiper, (1 - position) * 1e6);
    gain_network.resistor(wiper, ground, position * 1e6);
    gain_network.capacitor(top, wiper, 1e-9);
    gain_network.resistor(wiper, grid, 470e3);
    gain_network.capacitor(grid, ground, 20e-12 + miller);
    gain_network.prepare(rate * factor);
}

// the tone stack of the selected channel and its Master
void RectifierAmp::build_tone_stack() {
    enum { source, treble_top, slope, treble_bottom, bass_bottom, mid_wiper, treble_wiper,
           shunt, shunt_end, out, nodes };
    const Switches& closed = switches[applied_mode];
    const double t = controls[treble];
    const double b = audio_taper(controls[bass]);
    const double m = controls[mid];
    const double v = audio_taper(controls[master]);

    tone.clear(nodes, out);
    tone.resistor(input, source, 1e3);
    tone.capacitor(source, treble_top, closed.red ? 680e-12 : 500e-12);
    tone.resistor(source, slope, 47e3);
    tone.capacitor(slope, treble_bottom, 20e-9);
    tone.capacitor(slope, mid_wiper, 20e-9);
    tone.resistor(treble_top, treble_wiper, (1 - t) * 250e3);
    tone.resistor(treble_wiper, treble_bottom, t * 250e3);
    tone.resistor(treble_bottom, bass_bottom, b * 1e6);
    tone.resistor(bass_bottom, mid_wiper, (1 - m) * 25e3);
    tone.resistor(mid_wiper, ground, m * 25e3);

    // the red channel's Presence is here, the orange one's in the power amp
    tone.resistor(treble_wiper, shunt, 22e3);
    tone.capacitor(shunt, shunt_end, 3e-9);
    tone.resistor(shunt_end, ground,
                  closed.red ? controls[presence] * 25e3 : closed.treble_rolloff ? 0 : 10e3);

    tone.resistor(treble_wiper, out, (1 - v) * 1e6);
    tone.resistor(out, ground, v * 1e6);
    if (closed.master_bypass) {
        tone.resistor(treble_wiper, out, 82e3);
        tone.capacitor(treble_wiper, out, 82e-12);
    }
    tone.prepare(rate * factor);
}

void RectifierAmp::build_power_amp() {
    enum { node, coupled, nodes };
    const Switches& closed = switches[applied_mode];
    const bool has_feedback = closed.feedback_resistor > 0;
    const double orange_presence = closed.red ? 0.5 : controls[presence];

    feedback.clear(nodes, node);
    if (has_feedback) {
        feedback.resistor(input, node, closed.feedback_resistor);
    }
    feedback.resistor(node, ground, 4.7e3);
    feedback.capacitor(node, coupled, 100e-9);
    feedback.resistor(coupled, ground, (1 - orange_presence) * 25e3 + 100);
    feedback.prepare(rate * factor);

    const double direct = feedback.direct_gain();
    power.build(150, [direct](double in) {
        return solve_increasing(-power_swing, power_swing, [&](double out) {
            return out - power_swing * std::tanh(power_gain * (in - direct * out) / power_swing);
        });
    });
}

void RectifierAmp::build_speaker() {
    const double resistor = switches[applied_mode].feedback_resistor;
    const double loop_gain = resistor > 0 ? power_gain * 4.7e3 / (resistor + 4.7e3) : 0;
    speaker_resonance.peak(resonance_frequency, resonance_q,
                           damped(resonance_rise, loop_gain), rate * factor);
    speaker_rise.high_shelf(inductance_frequency,
                            damped(inductance_rise, loop_gain), rate * factor);
}

void RectifierAmp::apply_controls() {
    const int wanted = std::min(std::max(mode, 0), mode_count - 1);
    const bool rewired = wanted != applied_mode;
    if (rectifier != applied_rectifier || variac != applied_variac) {
        applied_rectifier = rectifier;
        applied_variac = variac;
        supply.set(applied_rectifier, applied_variac, rate * factor);
    }
    if (!rewired && std::memcmp(controls, applied, sizeof(controls)) == 0) {
        return;
    }
    const bool all = rewired || applied[pre] < 0;
    const bool gain_moved = all || controls[pre] != applied[pre];
    const bool presence_moved = all || controls[presence] != applied[presence];
    applied_mode = wanted;
    std::memcpy(applied, controls, sizeof(controls));
    if (gain_moved) {
        build_gain_network();
    }
    build_tone_stack();
    if (presence_moved) {
        build_power_amp();
    }
    if (all) {
        build_speaker();
    }
    if (rewired) {
        reset();
    }
}

void RectifierAmp::set_rate(unsigned int sample_rate) {
    rate = sample_rate;
    factor = std::min<unsigned int>(MAX_UPSAMPLE,
                                    std::max(2.0, std::ceil(target_rate / sample_rate)));
    resampler.setup(sample_rate, factor);
    for (int bypassed = 0; bypassed < 2; ++bypassed) {
        input_stage[bypassed].prepare(rate * factor);
        second_stage[bypassed].prepare(rate * factor);
        fourth_stage[bypassed].prepare(rate * factor);
    }
    build_fixed();
    supply.set(applied_rectifier, applied_variac, rate * factor);
    std::fill(applied, applied + control_count, -1.0f);
    apply_controls();
    reset();
}

void RectifierAmp::reset() {
    for (int bypassed = 0; bypassed < 2; ++bypassed) {
        input_stage[bypassed].reset();
        second_stage[bypassed].reset();
        fourth_stage[bypassed].reset();
    }
    cold_clipper.reset();
    supply.reset();
    speaker_resonance.reset();
    speaker_rise.reset();
    for (gx_circuit::Network *network : {&gain_network, &clipper_input, &fourth_input, &tone,
                                         &inverter_input, &feedback, &transformer}) {
        network->reset();
    }
}

double RectifierAmp::amplify(double in) {
    const int bypassed = switches[applied_mode].cathode_capacitors;
    double signal = input_stage[bypassed].process(in);
    signal = second_stage[bypassed].process(gain_network.process(signal));
    signal = cold_clipper.process(clipper_input.process(signal));
    signal = fourth_stage[bypassed].process(fourth_input.process(signal));
    signal = inverter_input.process(tone.process(follower(signal)));
    // a lower supply scales the whole curve of the power amp down
    const double voltage = supply.voltage();
    const double swung = power((signal - feedback.state_output()) / voltage);
    const double out = swung * voltage;
    supply.load(std::fabs(swung) / power_swing);
    feedback.process(out);
    signal = speaker_rise.process(speaker_resonance.process(out / power_swing));
    return output_scale * transformer.process(signal);
}

void RectifierAmp::init(unsigned int samplingFreq, PluginDef *plugin) {
    static_cast<RectifierAmp*>(plugin)->set_rate(samplingFreq);
}

void RectifierAmp::clear(PluginDef *plugin) {
    static_cast<RectifierAmp*>(plugin)->reset();
}

void RectifierAmp::process(int count, float *input_, float *output, PluginDef *plugin) {
    RectifierAmp& self = *static_cast<RectifierAmp*>(plugin);
    self.apply_controls();
    for (int done = 0; done < count; done += block) {
        const int frames = std::min<int>(block, count - done);
        const int upsampled = frames * self.factor;
        self.resampler.up(frames, input_ + done, self.buffer);
        for (int i = 0; i < upsampled; ++i) {
            self.buffer[i] = self.amplify(self.buffer[i]);
        }
        self.resampler.down(frames, self.buffer, output + done);
    }
}

int RectifierAmp::regparam(const ParamReg& reg) {
    static const struct {
        const char *id;
        const char *name;
        float value;
    } list[control_count] = {
        {"rectifier.pre",      N_("Gain"),     0.5},
        {"rectifier.bass",     N_("Bass"),     0.5},
        {"rectifier.mid",      N_("Mid"),      0.5},
        {"rectifier.treble",   N_("Treble"),   0.5},
        {"rectifier.master",   N_("Master"),   0.3},
        {"rectifier.presence", N_("Presence"), 0.5},
    };
    RectifierAmp& self = *static_cast<RectifierAmp*>(reg.plugin);
    for (int i = 0; i < control_count; ++i) {
        reg.registerFloatVar(list[i].id, list[i].name, "S", list[i].name,
                             &self.controls[i], list[i].value, 0.0, 1.0, 0.01, 0);
    }
    reg.registerIntVar("rectifier.mode", N_("Mode"), "S", N_("Mode"), &self.mode,
                       red_normal, orange_clean, red_vintage, mode_names);
    reg.registerIntVar("rectifier.diodes", N_("Rectifier"), "S", N_("Rectifier"),
                       &self.rectifier, 0, 0, 1, rectifier_names);
    reg.registerIntVar("rectifier.supply", N_("Power"), "S", N_("Power"),
                       &self.variac, 0, 0, 1, variac_names);
    return 0;
}

int RectifierAmp::load_ui(const UiBuilder& builder, int form) {
    if (!(form & UI_FORM_STACK)) {
        return -1;
    }
    builder.openHorizontalhideBox("");
    builder.create_master_slider("rectifier.pre", N_("Gain"));
    builder.closeBox();
    builder.openHorizontalBox("");
    builder.create_selector("rectifier.mode", N_("Mode"));
    builder.create_selector("rectifier.diodes", N_("Rectifier"));
    builder.create_selector("rectifier.supply", N_("Power"));
    builder.create_small_rackknob("rectifier.pre", N_("Gain"));
    builder.create_small_rackknob("rectifier.bass", N_("Bass"));
    builder.create_small_rackknob("rectifier.mid", N_("Mid"));
    builder.create_small_rackknob("rectifier.treble", N_("Treble"));
    builder.create_small_rackknob("rectifier.master", N_("Master"));
    builder.create_small_rackknob("rectifier.presence", N_("Presence"));
    builder.closeBox();
    return 0;
}

} // namespace gx_engine
