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
#include "gx_high_gain.h"
#include "gx_plugin.h"
#include "gx_resampler.h"

namespace gx_engine {

/* A static transfer curve, looked up with linear interpolation. */
class Curve {
public:
    template<class F> void build(double limit, F f) {
        range = limit;
        values.resize(size);
        for (int i = 0; i < size; ++i) {
            values[i] = f(-range + 2 * range * i / (size - 1));
        }
    }
    double operator()(double x) const;

private:
    static const int size = 6001;
    std::vector<float> values;
    double range = 1;
};

/* A second order equalizer. */
class Biquad {
public:
    void peak(double frequency, double q, double decibels, double sample_rate);
    void high_shelf(double frequency, double decibels, double sample_rate);
    void reset();
    double process(double in);

private:
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double s1 = 0, s2 = 0;

    void set(double n0, double n1, double n2, double d0, double d1, double d2);
};

/* The high voltage as a share of nominal. It sags with the current the output
 * tubes draw, and further through tube rectifiers than through diodes. */
class PowerSupply {
public:
    void set(bool tube_rectifier, bool spongy, double sample_rate);
    void reset();
    double voltage() const;
    void load(double output);      // 0 at rest, 1 at full output

private:
    double idle = 1;
    double depth = 0;
    double step = 0;
    double drawn = 0;
};

class RectifierAmp: public PluginDef {
public:
    RectifierAmp();

private:
    enum { control_count = 6, block = 64 };
    enum Control { pre, bass, mid, treble, master, presence };

    float controls[control_count];
    float applied[control_count];
    int mode;
    int applied_mode;
    int rectifier;
    int applied_rectifier;
    int variac;
    int applied_variac;
    double rate;
    unsigned int factor;
    gx_resample::SimpleResampler resampler;
    // each in a version without and with its cathode capacitor
    TriodeStage input_stage[2];
    TriodeStage second_stage[2];
    TriodeStage fourth_stage[2];
    TriodeStage cold_clipper;
    Curve follower;
    gx_circuit::Network gain_network;
    gx_circuit::Network clipper_input;
    gx_circuit::Network fourth_input;
    gx_circuit::Network tone;
    gx_circuit::Network inverter_input;
    gx_circuit::Network feedback;
    gx_circuit::Network transformer;
    Curve power;
    PowerSupply supply;
    Biquad speaker_resonance;
    Biquad speaker_rise;
    float buffer[block * MAX_UPSAMPLE];

    void build_follower();
    void build_fixed();
    void build_gain_network();
    void build_tone_stack();
    void build_power_amp();
    void build_speaker();
    void apply_controls();
    void set_rate(unsigned int sample_rate);
    void reset();
    double amplify(double in);

    static void init(unsigned int samplingFreq, PluginDef *plugin);
    static void clear(PluginDef *plugin);
    static void process(int count, float *input, float *output, PluginDef *plugin);
    static int regparam(const ParamReg& reg);
    static int load_ui(const UiBuilder& builder, int form);
};

} // namespace gx_engine
