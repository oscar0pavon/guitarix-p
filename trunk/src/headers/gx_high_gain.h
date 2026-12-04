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

#include <vector>

#include "gx_circuit.h"
#include "gx_plugin.h"
#include "gx_resampler.h"

namespace gx_engine {

/* A 12AX7 stage: its static curve and, if bypassed, the cathode capacitor. */
class TriodeStage {
public:
    struct Values {
        double supply;
        double plate_resistor;
        double cathode_resistor;
        double cathode_capacitor;  // 0: not bypassed
        double grid_resistor;
    };

    void build(const Values& values);
    void prepare(double sample_rate);
    void reset();
    double process(double grid);
    double idle_plate_voltage() const;

private:
    Values part = {};
    std::vector<float> current;
    double idle_current = 0;
    double idle_cathode = 0;
    double cathode = 0;
    double step = 0;

    double lookup(double grid) const;
};

/* Local feedback around a stage, as a closed loop curve. */
class FeedbackStage {
public:
    void build(const TriodeStage::Values& values, double input_resistor,
               double feedback_resistor, double grid_leak);
    double process(double in) const;

private:
    std::vector<float> output;
};

class PowerAmp {
public:
    void set_controls(float resonance, float presence, double sample_rate);
    void reset();
    double process(double in);

private:
    gx_circuit::Network feedback;
    std::vector<float> closed_loop;
};

class HighGainAmp: public PluginDef {
public:
    HighGainAmp();

private:
    enum { control_count = 7, block = 64 };
    enum Control { pre, low, mid, high, post, resonance, presence };

    float controls[control_count];
    float applied[control_count];
    int voicing;
    int applied_voicing;
    int channel;
    int applied_channel;
    double rate;
    unsigned int factor;
    gx_resample::SimpleResampler resampler;
    TriodeStage stage[5];
    FeedbackStage driver;
    TriodeStage rhythm_stage[2];
    TriodeStage recovery;
    gx_circuit::Network coupling[4];
    gx_circuit::Network tone;
    gx_circuit::Network inverter_input;
    PowerAmp power;
    gx_circuit::Network transformer;
    float buffer[block * MAX_UPSAMPLE];

    void set_rate(unsigned int sample_rate);
    void reset();
    void build_coupling();
    void build_tone_stack();
    void build_rhythm_coupling();
    void build_rhythm_tone_stack();
    void build_output();
    void apply_controls();
    double lead_preamp(double in);
    double rhythm_preamp(double in);
    double amplify(double in);

    static void init(unsigned int samplingFreq, PluginDef *plugin);
    static void clear(PluginDef *plugin);
    static void process(int count, float *input, float *output, PluginDef *plugin);
    static int regparam(const ParamReg& reg);
    static int load_ui(const UiBuilder& builder, int form);
};

} // namespace gx_engine
