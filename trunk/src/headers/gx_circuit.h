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

namespace gx_circuit {

const int ground = -1;
const int input = -2;

/*
 * Resistors and capacitors driven by one voltage source, solved by nodal
 * analysis with trapezoidal integration. Nodes are numbered from 0.
 */
class Network {
public:
    static const int max_nodes = 12;

    void clear(int nodes, int output);
    void resistor(int a, int b, double ohms);
    void capacitor(int a, int b, double farads);
    void prepare(double sample_rate);
    void reset();

    double direct_gain() const { return gain; }
    double state_output() const;
    double process(double in);

private:
    struct Part {
        int a;
        int b;
        double value;
        double conductance;
        double history;
    };

    std::vector<Part> resistors;
    std::vector<Part> capacitors;
    int size = 0;
    int out = 0;
    double inverse[max_nodes][max_nodes] = {};
    double drive[max_nodes] = {};
    double gain = 0;

    void history_currents(double *currents) const;
};

} // namespace gx_circuit
