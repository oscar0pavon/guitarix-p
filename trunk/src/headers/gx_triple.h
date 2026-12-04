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

#include "gx_circuit.h"
#include "gx_high_gain.h"
#include "gx_plugin.h"
#include "gx_rectifier.h"
#include "gx_resampler.h"

namespace gx_engine {

class TripleAmp: public PluginDef {
public:
    TripleAmp();

    enum Channel { green, blue, red, channel_count };

    // the AC voltage after each stage for a sine, as the schematic's test points
    enum TestPoint { first_plate, second_plate, third_plate, fourth_plate, fifth_plate,
                     sixth_plate, follower_out, preamp_out, test_points };
    void measure(double amplitude, double frequency, double *rms);

private:
    enum { control_count = 7, block = 64, coupling_count = 5 };
    enum Control { pre, bass, mid, treble, master, presence, resonance };

    float controls[control_count];
    float applied[control_count];
    int mode;
    int applied_mode;
    double rate;
    unsigned int factor;
    gx_resample::SimpleResampler resampler;
    TriodeStage lead[5];           // the red channel up to its feedback stage
    FeedbackStage lead_driver;
    TriodeStage rhythm[4];         // the green and blue channels
    Curve lead_follower;
    Curve rhythm_follower;
    gx_circuit::Network coupling[coupling_count];
    gx_circuit::Network tone;
    gx_circuit::Network inverter_input;
    PowerAmp power;
    gx_circuit::Network transformer;
    double *probe;
    float buffer[block * MAX_UPSAMPLE];

    void build_followers();
    void build_fixed();
    void build_lead_coupling();
    void build_rhythm_coupling();
    void build_tone_stack();
    void apply_controls();
    void set_rate(unsigned int sample_rate);
    void reset();
    void watch(TestPoint point, double volts);
    double lead_preamp(double in);
    double rhythm_preamp(double in);
    double preamp(double in);
    double amplify(double in);

    static void init(unsigned int samplingFreq, PluginDef *plugin);
    static void clear(PluginDef *plugin);
    static void process(int count, float *input, float *output, PluginDef *plugin);
    static int regparam(const ParamReg& reg);
    static int load_ui(const UiBuilder& builder, int form);
};

} // namespace gx_engine
