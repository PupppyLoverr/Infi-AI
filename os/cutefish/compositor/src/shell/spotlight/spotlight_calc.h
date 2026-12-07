// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_SPOTLIGHT_SPOTLIGHT_CALC_H_
#define CUTEFISH_SHELL_SPOTLIGHT_SPOTLIGHT_CALC_H_

#include <optional>
#include <string>

namespace cutefish::shell::spotlight {

// What the search field's text means as arithmetic or a unit conversion.
struct CalcResult {
    std::string value;      // "42", "3.2808 ft", "212 °F"
    std::string expression; // the query, tidied: "100 °C to °F"
    bool conversion = false;
    double number = 0;
};

// Arithmetic ("(3+4)*2^3", "20% of 50", "50 + 10%", "sqrt(2)", "5!", "17 mod 5", "0xff + 1") and
// unit conversion ("5 km to mi", "72 f in c", "3 gb to mb"). Nothing for text that is not either,
// and nothing for a bare number: the field is also where names are typed.
std::optional<CalcResult> evaluate(const std::string &query);

// Up to ten significant digits, no trailing zeros, thousands left alone, scientific when huge/tiny.
std::string formatNumber(double value);

} // namespace cutefish::shell::spotlight

#endif
