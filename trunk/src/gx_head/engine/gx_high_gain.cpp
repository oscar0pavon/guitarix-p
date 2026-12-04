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
 * A high gain amp. The lead channel has six triode stages and a tone stack,
 * the clean / crunch channel shares the first one and adds two. Both end in a
 * recovery stage and a push pull power amp with resonance and presence.
 */

#include <algorithm>
#include <cmath>
#include <cstring>

#include <glibmm/i18n.h>

#include "gx_high_gain.h"

namespace gx_engine {

namespace {

using gx_circuit::ground;
using gx_circuit::input;

const double table_low = -150;
const double table_high = 150;
const int table_size = 6001;
const double table_step = (table_high - table_low) / (table_size - 1);

const double supply_input = 287;
const double supply_driver = 314;
const double grid_conduction_resistance = 2500;
const double miller = 100e-12;
const double target_rate = 380000;

const double power_gain = 23;
const double power_swing = 30;
const double output_scale = 0.5;
const double rhythm_return = 0.25;

enum Voicing { tight, thick };

enum Channel { lead, clean, crunch };

const value_pair channel_names[] = {
    {"lead", N_("Lead")},
    {"clean", N_("Clean")},
    {"crunch", N_("Crunch")},
    {0, 0}
};

struct VoicingParts {
    double bright_capacitor;
    double bright_resistor;        // 0: none
    double second_coupling;
    double stack_load;
    double stack_snubber;
    double treble_capacitor;
};

const VoicingParts voicings[] = {
    {470e-12, 0,     1e-9,  47e3, 33e3, 470e-12},
    {2.2e-9,  470e3, 22e-9, 33e3, 47e3, 570e-12},
};

const value_pair voicing_names[] = {
    {"tight", N_("Tight")},
    {"thick", N_("Thick")},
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

template<class F>
double solve_increasing(double low, double high, F f) {
    for (int i = 0; i < 50; ++i) {
        const double middle = 0.5 * (low + high);
        (f(middle) < 0 ? low : high) = middle;
    }
    return 0.5 * (low + high);
}

double after_grid_current(double grid, double grid_resistor) {
    return grid <= 0 ? grid :
        grid * grid_conduction_resistance / (grid_resistor + grid_conduction_resistance);
}

double load_line_current(double grid, double cathode, const TriodeStage::Values& v) {
    return solve_increasing(0, v.supply / v.plate_resistor, [&](double i) {
        return i - plate_current(grid, v.supply - i * v.plate_resistor - cathode);
    });
}

double degenerated_current(double grid, const TriodeStage::Values& v) {
    return solve_increasing(0, v.supply / v.plate_resistor, [&](double i) {
        const double cathode = i * v.cathode_resistor;
        return i - plate_current(after_grid_current(grid - cathode, v.grid_resistor),
                                 v.supply - i * v.plate_resistor - cathode);
    });
}

double interpolate(const std::vector<float>& table, double x) {
    const double position = (std::min(std::max(x, table_low), table_high) - table_low) / table_step;
    const int index = std::min(static_cast<int>(position), table_size - 2);
    return table[index] + (position - index) * (table[index + 1] - table[index]);
}

double audio_taper(double position) {
    return (std::pow(30.0, position) - 1) / 29;
}

} // namespace

void TriodeStage::build(const Values& values) {
    part = values;
    idle_current = degenerated_current(0, part);
    idle_cathode = idle_current * part.cathode_resistor;
    current.resize(table_size);
    for (int i = 0; i < table_size; ++i) {
        const double grid = table_low + i * table_step;
        current[i] = part.cathode_capacitor > 0 ?
            load_line_current(after_grid_current(grid, part.grid_resistor), idle_cathode, part) :
            degenerated_current(grid, part);
    }
    reset();
}

void TriodeStage::prepare(double sample_rate) {
    step = part.cathode_capacitor > 0 ? 1 / (sample_rate * part.cathode_capacitor) : 0;
}

void TriodeStage::reset() {
    cathode = idle_cathode;
}

double TriodeStage::lookup(double grid) const {
    return interpolate(current, grid);
}

double TriodeStage::process(double grid) {
    double i;
    if (part.cathode_capacitor > 0) {
        i = lookup(grid - cathode);
        cathode += (i - cathode / part.cathode_resistor) * step;
    } else {
        i = lookup(grid);
    }
    return (idle_current - i) * part.plate_resistor;
}

double TriodeStage::idle_plate_voltage() const {
    return part.supply - idle_current * part.plate_resistor;
}

void FeedbackStage::build(const TriodeStage::Values& values, double input_resistor,
                          double feedback_resistor, double grid_leak) {
    const double idle = degenerated_current(0, values);
    const double conductance = 1 / input_resistor + 1 / feedback_resistor + 1 / grid_leak;
    output.resize(table_size);
    for (int i = 0; i < table_size; ++i) {
        const double in = table_low + i * table_step;
        output[i] = solve_increasing(-values.supply, values.supply, [&](double out) {
            const double grid = (in / input_resistor + out / feedback_resistor) / conductance;
            return out - (idle - degenerated_current(grid, values)) * values.plate_resistor;
        });
    }
}

double FeedbackStage::process(double in) const {
    return interpolate(output, in);
}

void PowerAmp::set_controls(float resonance, float presence, double sample_rate) {
    enum { node, wiper, nodes };
    const int send = 2;
    feedback.clear(nodes + 1, node);
    feedback.resistor(input, send, 39e3);
    feedback.resistor(send, node, audio_taper(resonance) * 1e6);
    feedback.capacitor(send, node, 6.8e-9);
    feedback.resistor(node, ground, 4.7e3);
    feedback.resistor(node, wiper, (1 - presence) * 100e3 + 100);
    feedback.capacitor(wiper, ground, 133e-9);
    feedback.prepare(sample_rate);

    const double direct = feedback.direct_gain();
    closed_loop.resize(table_size);
    for (int i = 0; i < table_size; ++i) {
        const double in = table_low + i * table_step;
        closed_loop[i] = solve_increasing(-power_swing, power_swing, [&](double out) {
            return out - power_swing * std::tanh(power_gain * (in - direct * out) / power_swing);
        });
    }
}

void PowerAmp::reset() {
    feedback.reset();
}

double PowerAmp::process(double in) {
    const double out = interpolate(closed_loop, in - feedback.state_output());
    feedback.process(out);
    return out / power_swing;
}

HighGainAmp::HighGainAmp()
    : PluginDef(), controls(), applied(), voicing(), applied_voicing(),
      channel(), applied_channel(), rate(), factor(1) {
    version = PLUGINDEF_VERSION;
    id = "highgain";
    name = N_("High Gain Amp");
    shortname = "High Gain";
    category = N_("Distortion");
    description = N_("Six stage high gain amp with power amp");
    mono_audio = process;
    set_samplerate = init;
    clear_state = clear;
    register_params = regparam;
    PluginDef::load_ui = HighGainAmp::load_ui;

    stage[0].build({supply_input, 210e3, 1.82e3, 1e-6, 68e3});
    stage[1].build({supply_input, 100e3, 1.82e3, 1e-6, 470e3});
    stage[2].build({supply_input, 100e3, 39e3, 0, 470e3});
    stage[3].build({supply_driver, 220e3, 1.82e3, 1e-6, 220e3});
    stage[4].build({supply_driver, 220e3, 2.2e3, 0, 90e3});
    driver.build({supply_driver, 100e3, 2.2e3, 0, 1e3}, 1e6, 1e6, 1e6);
    rhythm_stage[0].build({supply_input, 220e3, 2.21e3, 330e-9, 470e3});
    rhythm_stage[1].build({supply_input, 220e3, 2.21e3, 2.2e-6, 150e3});
    recovery.build({supply_driver, 68e3, 3.3e3, 4.7e-9, 150e3});
}

void HighGainAmp::build_coupling() {
    const double rate_up = rate * factor;
    const double position = audio_taper(controls[pre]);
    enum { a, b, top, wiper, grid };
    const VoicingParts& parts = voicings[applied_voicing];

    gx_circuit::Network& first = coupling[0];
    first.clear(5, grid);
    first.resistor(input, a, 48e3);
    first.capacitor(a, b, 22e-9);
    first.resistor(b, ground, 1e6);
    first.capacitor(b, top, parts.bright_capacitor);
    if (parts.bright_resistor > 0) {
        first.resistor(b, top, parts.bright_resistor);
    }
    first.resistor(top, ground, 1e6);
    first.resistor(top, wiper, (1 - position) * 1e6);
    first.resistor(wiper, ground, position * 1e6);
    first.resistor(top, wiper, 1e6);
    first.capacitor(top, wiper, 1e-9);
    first.resistor(wiper, grid, 470e3);
    first.capacitor(grid, ground, miller);

    gx_circuit::Network& second = coupling[1];
    second.clear(3, 2);
    second.resistor(input, 0, 38e3);
    second.capacitor(0, 1, voicings[applied_voicing].second_coupling);
    second.resistor(1, 2, 470e3);
    second.resistor(2, ground, 1e6);
    second.capacitor(2, ground, miller);

    gx_circuit::Network& third = coupling[2];
    third.clear(3, 2);
    third.resistor(input, 0, 98e3);
    third.capacitor(0, 1, 22e-9);
    third.capacitor(1, ground, 1e-9);
    third.resistor(1, ground, 330e3);
    third.resistor(1, 2, 220e3);
    third.capacitor(2, ground, miller);

    gx_circuit::Network& fourth = coupling[3];
    fourth.clear(3, 2);
    fourth.resistor(input, 0, 48e3);
    fourth.capacitor(0, 1, 22e-9);
    fourth.resistor(1, 2, 1e6);
    fourth.resistor(2, ground, 100e3);
    fourth.capacitor(2, ground, miller);

    for (gx_circuit::Network& network : coupling) {
        network.prepare(rate_up);
    }
}

void HighGainAmp::build_tone_stack() {
    enum { source, coupled, drive, snub, treble, slope, bass, middle, wiper_high, out, nodes };
    const double h = controls[high];
    const double l = audio_taper(controls[low]);
    const double m = controls[mid];
    const double p = audio_taper(controls[post]);
    const int low_end = nodes;
    const VoicingParts& parts = voicings[applied_voicing];

    tone.clear(nodes + 1, out);
    tone.resistor(input, source, 3e3);
    tone.capacitor(source, coupled, 22e-9);
    tone.resistor(coupled, drive, 470e3);
    tone.resistor(drive, ground, parts.stack_load);
    tone.capacitor(drive, snub, 10e-9);
    tone.resistor(snub, ground, parts.stack_snubber);

    tone.capacitor(drive, treble, parts.treble_capacitor);
    tone.resistor(drive, slope, 47e3);
    tone.capacitor(slope, bass, 22e-9);
    tone.capacitor(slope, middle, 22e-9);
    tone.resistor(treble, wiper_high, (1 - h) * 250e3);
    tone.resistor(wiper_high, bass, h * 250e3);
    tone.resistor(bass, low_end, l * 1e6);
    tone.resistor(low_end, middle, (1 - m) * 50e3);
    tone.resistor(middle, ground, m * 50e3);
    tone.resistor(low_end, ground, 47e3);

    tone.resistor(wiper_high, ground, 1e6);
    tone.resistor(wiper_high, out, (1 - p) * 1e6);
    tone.resistor(out, ground, p * 1e6);
    tone.prepare(rate * factor);
}

void HighGainAmp::build_rhythm_coupling() {
    const double position = audio_taper(controls[pre]);
    enum { a, shared, muted_lead, top, shunt, wiper, grid, nodes };
    const bool is_clean = applied_channel == clean;

    gx_circuit::Network& first = coupling[0];
    first.clear(nodes, grid);
    first.resistor(input, a, 48e3);
    first.capacitor(a, shared, 22e-9);
    first.resistor(shared, ground, 1e6);
    first.capacitor(shared, muted_lead, 470e-12);
    first.resistor(muted_lead, ground, 500e3);
    first.capacitor(muted_lead, ground, 1e-9);
    if (is_clean) {
        first.resistor(shared, top, 470e3);
        first.capacitor(shared, top, 470e-12);
        first.resistor(top, ground, 22e3);
    } else {
        first.capacitor(shared, top, 2.2e-9);
    }
    first.resistor(is_clean ? top : ground, shunt, 6.8e3);
    first.capacitor(shunt, ground, 68e-9);
    first.resistor(top, wiper, (1 - position) * 1e6);
    first.resistor(wiper, ground, position * 1e6);
    first.capacitor(top, wiper, 6.8e-9);
    first.resistor(wiper, grid, 470e3);
    first.capacitor(wiper, grid, 470e-12);
    first.resistor(grid, ground, 470e3);
    first.capacitor(grid, ground, miller);
    first.prepare(rate * factor);

    gx_circuit::Network& second = coupling[1];
    second.clear(3, 2);
    second.resistor(input, 0, 48e3);
    second.capacitor(0, 1, 22e-9);
    second.resistor(1, 2, 470e3);
    second.resistor(2, ground, 220e3);
    second.capacitor(2, ground, miller);
    second.prepare(rate * factor);
}

void HighGainAmp::build_rhythm_tone_stack() {
    enum { source, drive, snub, shunt, treble, slope, bass, middle, wiper_high, out, nodes };
    const double h = controls[high];
    const double l = audio_taper(controls[low]);
    const double m = controls[mid];
    const double p = audio_taper(controls[post]);
    const int low_end = nodes;

    tone.clear(nodes + 1, out);
    tone.resistor(input, source, 48e3);
    tone.capacitor(source, drive, 100e-9);
    tone.capacitor(drive, snub, 3.3e-9);
    tone.resistor(snub, ground, 22e3);
    tone.capacitor(drive, ground, 2.2e-9);
    tone.resistor(drive, ground, 68e3);
    tone.capacitor(drive, shunt, 33e-9);
    tone.resistor(shunt, ground, applied_channel == crunch ? 82e3 : 100e6);
    if (applied_channel == crunch) {
        tone.resistor(drive, ground, 33e3);
    }

    tone.capacitor(drive, treble, 570e-12);
    tone.resistor(drive, slope, 33e3);
    tone.capacitor(slope, bass, 22e-9);
    tone.capacitor(slope, middle, 22e-9);
    tone.resistor(treble, wiper_high, (1 - h) * 250e3);
    tone.resistor(wiper_high, bass, h * 250e3);
    tone.resistor(bass, low_end, l * 1e6);
    tone.resistor(low_end, middle, (1 - m) * 10e3);
    tone.resistor(middle, ground, m * 10e3);

    tone.resistor(wiper_high, out, (1 - p) * 1e6);
    tone.resistor(out, ground, p * 1e6);
    tone.prepare(rate * factor);
}

void HighGainAmp::build_output() {
    inverter_input.clear(1, 0);
    inverter_input.capacitor(input, 0, 22e-9);
    inverter_input.resistor(0, ground, 1e6);
    inverter_input.prepare(rate * factor);

    transformer.clear(1, 0);
    transformer.capacitor(input, 0, 4e-6);
    transformer.resistor(0, ground, 1e3);
    transformer.prepare(rate * factor);
}

void HighGainAmp::apply_controls() {
    const int wanted = voicing == thick ? thick : tight;
    const int wanted_channel = std::min(std::max(channel, int(lead)), int(crunch));
    const bool rewired = wanted_channel != applied_channel;
    if (!rewired && wanted == applied_voicing &&
        std::memcmp(controls, applied, sizeof(controls)) == 0) {
        return;
    }
    applied_channel = wanted_channel;
    applied_voicing = wanted;
    std::memcpy(applied, controls, sizeof(controls));
    if (applied_channel == lead) {
        build_coupling();
        build_tone_stack();
    } else {
        build_rhythm_coupling();
        build_rhythm_tone_stack();
    }
    power.set_controls(controls[resonance], controls[presence], rate * factor);
    if (rewired) {
        reset();
    }
}

void HighGainAmp::set_rate(unsigned int sample_rate) {
    rate = sample_rate;
    factor = std::min<unsigned int>(MAX_UPSAMPLE,
                                    std::max(2.0, std::ceil(target_rate / sample_rate)));
    resampler.setup(sample_rate, factor);
    for (TriodeStage& s : stage) {
        s.prepare(rate * factor);
    }
    for (TriodeStage& s : rhythm_stage) {
        s.prepare(rate * factor);
    }
    recovery.prepare(rate * factor);
    build_output();
    std::fill(applied, applied + control_count, -1.0f);
    apply_controls();
    reset();
}

void HighGainAmp::reset() {
    for (TriodeStage& s : stage) {
        s.reset();
    }
    for (TriodeStage& s : rhythm_stage) {
        s.reset();
    }
    recovery.reset();
    for (gx_circuit::Network& network : coupling) {
        network.reset();
    }
    tone.reset();
    inverter_input.reset();
    power.reset();
    transformer.reset();
}

double HighGainAmp::lead_preamp(double signal) {
    for (int i = 1; i < 5; ++i) {
        signal = stage[i].process(coupling[i - 1].process(signal));
    }
    return driver.process(signal);
}

double HighGainAmp::rhythm_preamp(double signal) {
    for (int i = 0; i < 2; ++i) {
        signal = rhythm_stage[i].process(coupling[i].process(signal));
    }
    return signal;
}

double HighGainAmp::amplify(double in) {
    double signal = stage[0].process(in);
    if (applied_channel == lead) {
        signal = tone.process(lead_preamp(signal));
    } else {
        signal = rhythm_return * tone.process(rhythm_preamp(signal));
    }
    signal = recovery.process(signal);
    signal = power.process(inverter_input.process(signal));
    return output_scale * transformer.process(signal);
}

void HighGainAmp::init(unsigned int samplingFreq, PluginDef *plugin) {
    static_cast<HighGainAmp*>(plugin)->set_rate(samplingFreq);
}

void HighGainAmp::clear(PluginDef *plugin) {
    static_cast<HighGainAmp*>(plugin)->reset();
}

void HighGainAmp::process(int count, float *input_, float *output, PluginDef *plugin) {
    HighGainAmp& self = *static_cast<HighGainAmp*>(plugin);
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

int HighGainAmp::regparam(const ParamReg& reg) {
    static const struct {
        const char *id;
        const char *name;
        float value;
    } list[control_count] = {
        {"highgain.pre",       N_("Pre"),       0.5},
        {"highgain.low",       N_("Low"),       0.5},
        {"highgain.mid",       N_("Mid"),       0.5},
        {"highgain.high",      N_("High"),      0.5},
        {"highgain.post",      N_("Post"),      0.3},
        {"highgain.resonance", N_("Resonance"), 0.5},
        {"highgain.presence",  N_("Presence"),  0.5},
    };
    HighGainAmp& self = *static_cast<HighGainAmp*>(reg.plugin);
    for (int i = 0; i < control_count; ++i) {
        reg.registerFloatVar(list[i].id, list[i].name, "S", list[i].name,
                             &self.controls[i], list[i].value, 0.0, 1.0, 0.01, 0);
    }
    reg.registerIntVar("highgain.voicing", N_("Voicing"), "S", N_("Voicing"),
                       &self.voicing, tight, tight, thick, voicing_names);
    reg.registerIntVar("highgain.channel", N_("Channel"), "S", N_("Channel"),
                       &self.channel, lead, lead, crunch, channel_names);
    return 0;
}

int HighGainAmp::load_ui(const UiBuilder& builder, int form) {
    if (!(form & UI_FORM_STACK)) {
        return -1;
    }
    builder.openHorizontalhideBox("");
    builder.create_master_slider("highgain.pre", N_("Pre"));
    builder.closeBox();
    builder.openHorizontalBox("");
    builder.create_selector("highgain.channel", N_("Channel"));
    builder.create_selector("highgain.voicing", N_("Voicing"));
    builder.create_small_rackknob("highgain.pre", N_("Pre"));
    builder.create_small_rackknob("highgain.low", N_("Low"));
    builder.create_small_rackknob("highgain.mid", N_("Mid"));
    builder.create_small_rackknob("highgain.high", N_("High"));
    builder.create_small_rackknob("highgain.post", N_("Post"));
    builder.create_small_rackknob("highgain.resonance", N_("Resonance"));
    builder.create_small_rackknob("highgain.presence", N_("Presence"));
    builder.closeBox();
    return 0;
}

} // namespace gx_engine
