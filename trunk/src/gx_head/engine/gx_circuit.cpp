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

#include <algorithm>
#include <cmath>

#include "gx_circuit.h"

namespace gx_circuit {

namespace {

const double smallest_resistance = 1.0;

} // namespace

void Network::clear(int nodes, int output) {
    size = nodes;
    out = output;
    resistors.clear();
    const size_t parts = capacitors.size();
    for (size_t i = 0; i < parts; ++i) {
        capacitors[i].value = 0;
    }
}

void Network::resistor(int a, int b, double ohms) {
    resistors.push_back({a, b, ohms, 1 / std::max(ohms, smallest_resistance), 0});
}

void Network::capacitor(int a, int b, double farads) {
    for (Part& part : capacitors) {
        if (part.a == a && part.b == b && part.value == 0) {
            part.value = farads;
            return;
        }
    }
    capacitors.push_back({a, b, farads, 0, 0});
}

void Network::prepare(double sample_rate) {
    double matrix[max_nodes][2 * max_nodes] = {};
    std::fill(drive, drive + max_nodes, 0.0);

    auto stamp = [&](const Part& part) {
        const double g = part.conductance;
        if (part.a >= 0) {
            matrix[part.a][part.a] += g;
            if (part.b >= 0) matrix[part.a][part.b] -= g;
            if (part.b == input) drive[part.a] += g;
        }
        if (part.b >= 0) {
            matrix[part.b][part.b] += g;
            if (part.a >= 0) matrix[part.b][part.a] -= g;
            if (part.a == input) drive[part.b] += g;
        }
    };
    for (const Part& part : resistors) {
        stamp(part);
    }
    for (Part& part : capacitors) {
        part.conductance = 2 * part.value * sample_rate;
        stamp(part);
    }

    for (int row = 0; row < size; ++row) {
        matrix[row][size + row] = 1;
    }
    for (int column = 0; column < size; ++column) {
        const double pivot = matrix[column][column];
        for (int k = 0; k < 2 * size; ++k) {
            matrix[column][k] /= pivot;
        }
        for (int row = 0; row < size; ++row) {
            const double factor = matrix[row][column];
            if (row == column || factor == 0) {
                continue;
            }
            for (int k = 0; k < 2 * size; ++k) {
                matrix[row][k] -= factor * matrix[column][k];
            }
        }
    }
    for (int row = 0; row < size; ++row) {
        for (int column = 0; column < size; ++column) {
            inverse[row][column] = matrix[row][size + column];
        }
    }

    gain = 0;
    for (int column = 0; column < size; ++column) {
        gain += inverse[out][column] * drive[column];
    }
}

void Network::reset() {
    for (Part& part : capacitors) {
        part.history = 0;
    }
}

void Network::history_currents(double *currents) const {
    for (const Part& part : capacitors) {
        if (part.a >= 0) currents[part.a] += part.history;
        if (part.b >= 0) currents[part.b] -= part.history;
    }
}

double Network::state_output() const {
    double currents[max_nodes] = {};
    history_currents(currents);
    double result = 0;
    for (int column = 0; column < size; ++column) {
        result += inverse[out][column] * currents[column];
    }
    return result;
}

double Network::process(double in) {
    double currents[max_nodes] = {};
    history_currents(currents);
    for (int node = 0; node < size; ++node) {
        currents[node] += drive[node] * in;
    }
    double voltage[max_nodes];
    for (int row = 0; row < size; ++row) {
        double sum = 0;
        for (int column = 0; column < size; ++column) {
            sum += inverse[row][column] * currents[column];
        }
        voltage[row] = sum;
    }
    auto at = [&](int node) { return node >= 0 ? voltage[node] : node == input ? in : 0.0; };
    for (Part& part : capacitors) {
        part.history = 2 * part.conductance * (at(part.a) - at(part.b)) - part.history;
    }
    return voltage[out];
}

} // namespace gx_circuit
