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
 * The EVH 5150 III 50W: a red channel of six stages and a clean / crunch pair
 * sharing their stages, each ending in a cathode follower and a tone stack,
 * then the push pull power amp with resonance and presence.
 */

#include <algorithm>
#include <cmath>
#include <cstring>

#include <glibmm/i18n.h>

#include "gx_triple.h"

namespace gx_engine {

namespace {

using gx_circuit::ground;
using gx_circuit::input;

const double supply_early = 273;
const double supply_late = 317;
const double follower_resistor = 100e3;
const double grid_conduction_resistance = 2500;
const double miller = 100e-12;
const double zener_clamp = 16.7;
const double target_rate = 380000;

// the test points: this much preamp output is 17 dB below full power
const double power_amp_drive = 2.8;
const double power_swing = 30;
const double output_scale = 0.5;

const value_pair mode_names[] = {
    {"green", N_("Green Clean")},
    {"blue", N_("Blue Crunch")},
    {"red", N_("Red Lead")},
    {0, 0}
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

double follower_cathode(double grid, double source) {
    double low = 0, high = supply_late;
    for (int i = 0; i < 50; ++i) {
        const double cathode = 0.5 * (low + high);
        double drive = grid - cathode;
        if (drive > 0) {
            drive *= grid_conduction_resistance / (source + grid_conduction_resistance);
        }
        (cathode / follower_resistor < plate_current(drive, supply_late - cathode) ?
         low : high) = cathode;
    }
    return 0.5 * (low + high);
}

// a follower on the divider after a plate, which also biases it
void build_follower(Curve& curve, double bias, double source) {
    const double idle = follower_cathode(bias, source);
    curve.build(150, [bias, source, idle](double in) {
        return follower_cathode(bias + in, source) - idle;
    });
}

// a pot whose wiper is at this share of the way at half a turn
double taper(double position, double half) {
    const double base = std::pow(1 / half - 1, 2);
    return (std::pow(base, position) - 1) / (base - 1);
}

} // namespace

TripleAmp::TripleAmp()
    : PluginDef(), controls(), applied(), mode(), applied_mode(), rate(), factor(1), probe() {
    version = PLUGINDEF_VERSION;
    id = "triple";
    name = N_("Triple Lead Amp");
    shortname = "Triple Lead";
    category = N_("Distortion");
    description = N_("Three channel high gain amp with power amp");
    mono_audio = process;
    set_samplerate = init;
    clear_state = clear;
    register_params = regparam;
    PluginDef::load_ui = TripleAmp::load_ui;

    // V1-A, V2-A, V2-B, V3-A, V3-B and V4-A with its feedback
    lead[0].build({supply_early, 220e3, 1.8e3, 1e-6, 68e3});
    lead[1].build({supply_early, 100e3, 1.8e3, 1e-6, 480e3});
    lead[2].build({supply_early, 100e3, 18e3, 0, 400e3});
    lead[3].build({supply_late, 220e3, 1.8e3, 1e-6, 220e3});
    lead_driver.build({supply_late, 100e3, 2.2e3, 0, 1e3}, 1e6, 1e6, 1e6);
    // V3-B
    lead[4].build({supply_late, 220e3, 2.2e3, 0, 130e3});
    // V1-B, V5-A, V5-B and V6-A
    rhythm[0].build({supply_early, 100e3, 1.5e3, 1e-6, 10e3});
    rhythm[1].build({supply_early, 100e3, 1.5e3, 22e-6, 68e3});
    rhythm[2].build({supply_early, 100e3, 1.5e3, 0, 180e3});
    rhythm[3].build({supply_late, 100e3, 1.5e3, 0, 150e3});
    build_followers();
}

void TripleAmp::build_followers() {
    TriodeStage driver;
    driver.build({supply_late, 100e3, 2.2e3, 0, 1e3});
    build_follower(lead_follower, driver.idle_plate_voltage() * 550 / 1110, 158e3);
    build_follower(rhythm_follower, rhythm[3].idle_plate_voltage() * 580 / 1010, 111e3);
}

void TripleAmp::build_fixed() {
    inverter_input.clear(1, 0);
    inverter_input.capacitor(input, 0, 22e-9);
    inverter_input.resistor(0, ground, 1e6);
    inverter_input.prepare(rate * factor);

    transformer.clear(1, 0);
    transformer.capacitor(input, 0, 4e-6);
    transformer.resistor(0, ground, 1e3);
    transformer.prepare(rate * factor);
}

void TripleAmp::build_lead_coupling() {
    const double position = taper(controls[pre], 0.05);

    // the first plate, its snubber and the Gain pot
    enum { plate, snubber, top, wiper, grid, nodes };
    gx_circuit::Network& first = coupling[0];
    first.clear(nodes, grid);
    first.resistor(input, plate, 48e3);
    first.resistor(plate, snubber, 68e3);
    first.capacitor(snubber, ground, 830e-12);
    first.capacitor(plate, top, 470e-12);
    first.resistor(top, ground, 1e6);
    first.resistor(top, wiper, (1 - position) * 1e6);
    first.resistor(wiper, ground, position * 1e6);
    first.capacitor(top, wiper, 1e-9);
    first.resistor(wiper, ground, 1e6);
    first.resistor(wiper, grid, 480e3);
    first.capacitor(grid, ground, miller);

    gx_circuit::Network& second = coupling[1];
    second.clear(3, 2);
    second.resistor(input, 0, 38e3);
    second.capacitor(0, 1, 1e-9);
    second.resistor(1, 2, 470e3);
    second.resistor(2, ground, 820e3);
    second.capacitor(2, ground, 10e-12);

    // the 1 nF across the cold stage's plate resistor
    gx_circuit::Network& third = coupling[2];
    third.clear(3, 2);
    third.resistor(input, 0, 90e3);
    third.capacitor(0, ground, 1e-9);
    third.capacitor(0, 1, 22e-9);
    third.resistor(1, ground, 330e3);
    third.resistor(1, 2, 220e3);
    third.capacitor(2, ground, miller);

    gx_circuit::Network& fourth = coupling[3];
    fourth.clear(3, 2);
    fourth.resistor(input, 0, 48e3);
    fourth.capacitor(0, 1, 22e-9);
    fourth.resistor(1, 2, 1e6);
    fourth.resistor(2, ground, 150e3);
    fourth.capacitor(2, ground, miller);

    gx_circuit::Network& fifth = coupling[4];
    fifth.clear(1, 0);
    fifth.capacitor(input, 0, 22e-9);
    fifth.resistor(0, ground, 1e6);
}

void TripleAmp::build_rhythm_coupling() {
    const double position = taper(controls[pre], 0.3);
    const bool clean = applied_mode == green;

    enum { plate, middle, tap, series, wiper, nodes };
    gx_circuit::Network& first = coupling[0];
    first.clear(nodes, wiper);
    first.resistor(input, plate, 38e3);
    if (clean) {
        first.capacitor(plate, middle, 4.7e-9);
        first.resistor(middle, tap, 330e3);
        first.capacitor(middle, series, 220e-12);
        first.resistor(series, tap, 220e3);
        first.resistor(tap, ground, 27e3);
    } else {
        first.capacitor(plate, series, 750e-12);
        first.resistor(series, tap, 100e3);
        first.resistor(middle, ground, 1e6);
    }
    first.resistor(tap, wiper, (1 - position) * 250e3);
    first.resistor(wiper, ground, position * 250e3);
    first.resistor(wiper, ground, 470e3);
    first.capacitor(wiper, ground, miller);

    gx_circuit::Network& second = coupling[1];
    second.clear(4, 3);
    second.resistor(input, 0, 38e3);
    second.capacitor(0, 1, 10e-9);
    second.resistor(1, ground, clean ? 100e6 : 330e3);
    second.resistor(1, 2, 390e3);
    second.resistor(2, ground, 180e3);
    if (clean) {
        second.resistor(2, ground, 10e3);
    }
    second.resistor(2, 3, 1e3);
    second.capacitor(3, ground, miller);

    // the 270 pF across the third plate resistor
    gx_circuit::Network& third = coupling[2];
    third.clear(3, 2);
    third.resistor(input, 0, 80e3);
    third.capacitor(0, ground, 270e-12);
    third.capacitor(0, 1, 3.3e-9);
    third.resistor(1, 2, 390e3);
    third.resistor(2, ground, 180e3);
    third.capacitor(2, ground, miller);
}

void TripleAmp::build_tone_stack() {
    enum { source, snubber, treble_top, slope, treble_bottom, bass_bottom, mid_wiper,
           treble_wiper, out, nodes };
    const bool is_red = applied_mode == red;
    const bool clean = applied_mode == green;
    const double t = controls[treble];
    const double b = taper(controls[bass], is_red ? 0.05 : 0.15);
    const double m = controls[mid];
    const double v = taper(controls[master], 0.3);

    tone.clear(nodes, out);
    // the green channel takes the follower directly
    tone.resistor(input, source, clean ? 600 : 43e3);
    tone.resistor(source, snubber, clean ? 100e6 : is_red ? 33e3 : 43e3);
    tone.capacitor(snubber, ground, 10e-9);
    tone.capacitor(source, treble_top, clean ? 250e-12 : 470e-12);
    tone.resistor(source, slope, clean ? 100e3 : 47e3);
    tone.capacitor(slope, treble_bottom, is_red ? 22e-9 : 100e-9);
    tone.capacitor(slope, mid_wiper, 22e-9);
    tone.resistor(treble_top, treble_wiper, (1 - t) * 250e3);
    tone.resistor(treble_wiper, treble_bottom, t * 250e3);
    tone.resistor(treble_bottom, bass_bottom, b * (is_red ? 1e6 : 250e3));
    tone.resistor(bass_bottom, mid_wiper, (1 - m) * 25e3);
    tone.resistor(mid_wiper, ground, m * 25e3);

    tone.resistor(treble_wiper, out, (1 - v) * 1e6);
    tone.resistor(out, ground, v * 1e6);
    tone.prepare(rate * factor);
}

void TripleAmp::apply_controls() {
    const int wanted = std::min(std::max(mode, int(green)), int(red));
    const bool rewired = wanted != applied_mode;
    if (!rewired && std::memcmp(controls, applied, sizeof(controls)) == 0) {
        return;
    }
    const bool all = rewired || applied[pre] < 0;
    const bool gain_moved = all || controls[pre] != applied[pre];
    const bool power_moved = all || controls[presence] != applied[presence] ||
        controls[resonance] != applied[resonance];
    applied_mode = wanted;
    std::memcpy(applied, controls, sizeof(controls));
    if (gain_moved) {
        if (applied_mode == red) {
            build_lead_coupling();
        } else {
            build_rhythm_coupling();
        }
        for (gx_circuit::Network& network : coupling) {
            network.prepare(rate * factor);
        }
    }
    build_tone_stack();
    if (power_moved) {
        power.set_controls(controls[resonance], controls[presence], rate * factor);
    }
    if (rewired) {
        reset();
    }
}

void TripleAmp::set_rate(unsigned int sample_rate) {
    rate = sample_rate;
    factor = std::min<unsigned int>(MAX_UPSAMPLE,
                                    std::max(2.0, std::ceil(target_rate / sample_rate)));
    resampler.setup(sample_rate, factor);
    for (TriodeStage& stage : lead) {
        stage.prepare(rate * factor);
    }
    for (TriodeStage& stage : rhythm) {
        stage.prepare(rate * factor);
    }
    build_fixed();
    std::fill(applied, applied + control_count, -1.0f);
    apply_controls();
    reset();
}

void TripleAmp::reset() {
    for (TriodeStage& stage : lead) {
        stage.reset();
    }
    for (TriodeStage& stage : rhythm) {
        stage.reset();
    }
    for (gx_circuit::Network& network : coupling) {
        network.reset();
    }
    tone.reset();
    inverter_input.reset();
    power.reset();
    transformer.reset();
}

void TripleAmp::watch(TestPoint point, double volts) {
    if (probe) {
        probe[point] += volts * volts;
    }
}

double TripleAmp::lead_preamp(double in) {
    double signal = lead[0].process(in);
    watch(first_plate, signal);
    // two zeners hold the second grid
    const double grid = coupling[0].process(signal);
    signal = lead[1].process(std::min(std::max(grid, -zener_clamp), zener_clamp));
    watch(second_plate, signal);
    signal = lead[2].process(coupling[1].process(signal));
    watch(third_plate, signal);
    signal = lead[3].process(coupling[2].process(signal));
    watch(fourth_plate, signal);
    signal = lead[4].process(coupling[3].process(signal));
    watch(fifth_plate, signal);
    signal = lead_driver.process(coupling[4].process(signal));
    watch(sixth_plate, signal);
    return lead_follower(signal * 220 / 780);
}

double TripleAmp::rhythm_preamp(double in) {
    double signal = rhythm[0].process(in);
    watch(first_plate, signal);
    for (int i = 1; i < 4; ++i) {
        signal = rhythm[i].process(coupling[i - 1].process(signal));
        watch(static_cast<TestPoint>(i), signal);
    }
    return rhythm_follower(signal * 150 / 580);
}

double TripleAmp::preamp(double in) {
    double signal = applied_mode == red ? lead_preamp(in) : rhythm_preamp(in);
    watch(follower_out, signal);
    signal = tone.process(signal);
    watch(preamp_out, signal);
    return signal;
}

double TripleAmp::amplify(double in) {
    const double signal = power.process(
        inverter_input.process(power_amp_drive * preamp(in)));
    return output_scale * transformer.process(signal);
}

void TripleAmp::measure(double amplitude, double frequency, double *rms) {
    apply_controls();
    reset();
    const int length = rate * factor / 2;
    double sum[test_points] = {};
    for (int i = 0; i < 2 * length; ++i) {
        probe = i < length ? nullptr : sum;
        preamp(amplitude * std::sin(2 * M_PI * frequency * i / (rate * factor)));
    }
    probe = nullptr;
    for (int i = 0; i < test_points; ++i) {
        rms[i] = std::sqrt(sum[i] / length);
    }
}

void TripleAmp::init(unsigned int samplingFreq, PluginDef *plugin) {
    static_cast<TripleAmp*>(plugin)->set_rate(samplingFreq);
}

void TripleAmp::clear(PluginDef *plugin) {
    static_cast<TripleAmp*>(plugin)->reset();
}

void TripleAmp::process(int count, float *input_, float *output, PluginDef *plugin) {
    TripleAmp& self = *static_cast<TripleAmp*>(plugin);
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

int TripleAmp::regparam(const ParamReg& reg) {
    static const struct {
        const char *id;
        const char *name;
        float value;
    } list[control_count] = {
        {"triple.pre",       N_("Gain"),      0.5},
        {"triple.bass",      N_("Low"),       0.5},
        {"triple.mid",       N_("Mid"),       0.5},
        {"triple.treble",    N_("High"),      0.5},
        {"triple.master",    N_("Volume"),    0.5},
        {"triple.presence",  N_("Presence"),  0.5},
        {"triple.resonance", N_("Resonance"), 0.5},
    };
    TripleAmp& self = *static_cast<TripleAmp*>(reg.plugin);
    for (int i = 0; i < control_count; ++i) {
        reg.registerFloatVar(list[i].id, list[i].name, "S", list[i].name,
                             &self.controls[i], list[i].value, 0.0, 1.0, 0.01, 0);
    }
    reg.registerIntVar("triple.mode", N_("Channel"), "S", N_("Channel"), &self.mode,
                       red, green, red, mode_names);
    return 0;
}

int TripleAmp::load_ui(const UiBuilder& builder, int form) {
    if (!(form & UI_FORM_STACK)) {
        return -1;
    }
    builder.openHorizontalhideBox("");
    builder.create_master_slider("triple.pre", N_("Gain"));
    builder.closeBox();
    builder.openHorizontalBox("");
    builder.create_selector("triple.mode", N_("Channel"));
    builder.create_small_rackknob("triple.pre", N_("Gain"));
    builder.create_small_rackknob("triple.bass", N_("Low"));
    builder.create_small_rackknob("triple.mid", N_("Mid"));
    builder.create_small_rackknob("triple.treble", N_("High"));
    builder.create_small_rackknob("triple.master", N_("Volume"));
    builder.create_small_rackknob("triple.presence", N_("Presence"));
    builder.create_small_rackknob("triple.resonance", N_("Resonance"));
    builder.closeBox();
    return 0;
}

} // namespace gx_engine
