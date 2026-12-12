// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/spotlight/spotlight_calc.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <vector>

namespace cutefish::shell::spotlight {

namespace {

std::string lowered(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

std::string trimmed(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a])))
        ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1])))
        --b;
    return s.substr(a, b - a);
}

// ---- Arithmetic ------------------------------------------------------------

struct Value {
    double v = 0;
    bool percent = false; // written with a trailing %, v already divided by 100
};

class Parser
{
public:
    explicit Parser(const std::string &text)
        : m_s(text)
    {
    }

    bool parse(double &out)
    {
        Value v = expression();
        skip();
        if (m_bad || m_i != m_s.size() || !std::isfinite(v.v))
            return false;
        out = v.v;
        return true;
    }
    bool usedOperator() const { return m_operator; }

private:
    const std::string &m_s;
    size_t m_i = 0;
    bool m_bad = false;
    bool m_operator = false;

    void skip()
    {
        while (m_i < m_s.size() && std::isspace(static_cast<unsigned char>(m_s[m_i])))
            ++m_i;
    }
    bool peekWord(const char *w)
    {
        skip();
        const size_t n = std::char_traits<char>::length(w);
        if (m_s.compare(m_i, n, w) != 0)
            return false;
        const size_t after = m_i + n;
        return after >= m_s.size() || !std::isalnum(static_cast<unsigned char>(m_s[after]));
    }
    bool eat(char c)
    {
        skip();
        if (m_i < m_s.size() && m_s[m_i] == c) {
            ++m_i;
            return true;
        }
        return false;
    }
    // UTF-8 operators people paste: × ÷ − ·
    bool eatUtf(const char *seq)
    {
        skip();
        const size_t n = std::char_traits<char>::length(seq);
        if (m_s.compare(m_i, n, seq) == 0) {
            m_i += n;
            return true;
        }
        return false;
    }

    Value expression()
    {
        Value l = term();
        for (;;) {
            if (eat('+')) {
                m_operator = true;
                Value r = term();
                if (r.percent)
                    r.v *= l.v;
                l = {l.v + r.v, false};
            } else if (eat('-') || eatUtf("\xE2\x88\x92")) {
                m_operator = true;
                Value r = term();
                if (r.percent)
                    r.v *= l.v;
                l = {l.v - r.v, false};
            } else {
                return l;
            }
        }
    }

    Value term()
    {
        Value l = unary();
        for (;;) {
            if (eat('*') || eatUtf("\xC3\x97") || eatUtf("\xC2\xB7") || peekWordEat("of") || peekWordEat("x")) {
                m_operator = true;
                Value r = unary();
                l = {l.v * r.v, false};
            } else if (eat('/') || eatUtf("\xC3\xB7")) {
                m_operator = true;
                Value r = unary();
                if (r.v == 0)
                    m_bad = true;
                l = {r.v == 0 ? 0 : l.v / r.v, false};
            } else if (peekWordEat("mod")) {
                m_operator = true;
                Value r = unary();
                if (r.v == 0)
                    m_bad = true;
                l = {r.v == 0 ? 0 : std::fmod(l.v, r.v), false};
            } else {
                return l;
            }
        }
    }
    bool peekWordEat(const char *w)
    {
        if (!peekWord(w))
            return false;
        m_i += std::char_traits<char>::length(w);
        return true;
    }

    Value power()
    {
        Value base = postfix();
        skip();
        if (eat('^') || (m_i + 1 < m_s.size() && m_s[m_i] == '*' && m_s[m_i + 1] == '*' && (m_i += 2))) {
            m_operator = true;
            Value e = unary(); // right associative; 2^-3 works
            return {std::pow(base.v, e.v), false};
        }
        return base;
    }

    // Binds looser than ^, as on paper: -3^2 is -9.
    Value unary()
    {
        if (eat('-') || eatUtf("\xE2\x88\x92")) {
            m_operator = true;
            Value v = unary();
            return {-v.v, v.percent};
        }
        if (eat('+'))
            return unary();
        return power();
    }

    Value postfix()
    {
        Value v = primary();
        for (;;) {
            skip();
            if (m_i < m_s.size() && m_s[m_i] == '%' && !startsModulo()) {
                ++m_i;
                m_operator = true;
                v = {v.v / 100.0, true};
            } else if (m_i < m_s.size() && m_s[m_i] == '!' && (m_i + 1 >= m_s.size() || m_s[m_i + 1] != '=')) {
                ++m_i;
                m_operator = true;
                if (v.v < 0 || v.v > 170 || v.v != std::floor(v.v)) {
                    m_bad = true;
                    return {0, false};
                }
                v = {std::tgamma(v.v + 1), false};
            } else {
                return v;
            }
        }
    }
    bool startsModulo() const { return false; }

    Value primary()
    {
        skip();
        if (m_i >= m_s.size()) {
            m_bad = true;
            return {};
        }
        const char c = m_s[m_i];
        if (c == '(') {
            ++m_i;
            Value v = expression();
            if (!eat(')'))
                m_bad = true;
            return {v.v, v.percent};
        }
        if (std::isdigit(static_cast<unsigned char>(c)) || c == '.')
            return number();
        if (std::isalpha(static_cast<unsigned char>(c)))
            return word();
        m_bad = true;
        return {};
    }

    Value number()
    {
        // 0x / 0b hex and binary.
        if (m_s[m_i] == '0' && m_i + 1 < m_s.size() && (m_s[m_i + 1] == 'x' || m_s[m_i + 1] == 'X' || m_s[m_i + 1] == 'b' || m_s[m_i + 1] == 'B')) {
            const int base = (m_s[m_i + 1] == 'x' || m_s[m_i + 1] == 'X') ? 16 : 2;
            size_t j = m_i + 2;
            while (j < m_s.size() && std::isxdigit(static_cast<unsigned char>(m_s[j])))
                ++j;
            if (j > m_i + 2) {
                const double v = double(std::strtoull(m_s.substr(m_i + 2, j - m_i - 2).c_str(), nullptr, base));
                m_i = j;
                m_operator = true;
                return {v, false};
            }
        }
        size_t j = m_i;
        bool dot = false, digits = false;
        while (j < m_s.size()) {
            const char d = m_s[j];
            if (std::isdigit(static_cast<unsigned char>(d))) {
                digits = true;
                ++j;
            } else if (d == '.' && !dot) {
                dot = true;
                ++j;
            } else if (d == '_' || (d == ',' && thousandsComma(j))) {
                ++j;
            } else {
                break;
            }
        }
        if (j < m_s.size() && (m_s[j] == 'e' || m_s[j] == 'E') && digits) {
            size_t k = j + 1;
            if (k < m_s.size() && (m_s[k] == '+' || m_s[k] == '-'))
                ++k;
            if (k < m_s.size() && std::isdigit(static_cast<unsigned char>(m_s[k]))) {
                while (k < m_s.size() && std::isdigit(static_cast<unsigned char>(m_s[k])))
                    ++k;
                j = k;
            }
        }
        if (!digits) {
            m_bad = true;
            return {};
        }
        std::string text;
        for (size_t k = m_i; k < j; ++k)
            if (m_s[k] != ',' && m_s[k] != '_')
                text += m_s[k];
        m_i = j;
        return {std::strtod(text.c_str(), nullptr), false};
    }
    // "1,234,567": a comma between digits followed by exactly three digits.
    bool thousandsComma(size_t at) const
    {
        if (at == 0 || !std::isdigit(static_cast<unsigned char>(m_s[at - 1])))
            return false;
        return digits3(at + 1) && (at + 4 >= m_s.size() || !std::isdigit(static_cast<unsigned char>(m_s[at + 4])));
    }
    bool digits3(size_t from) const
    {
        if (from + 3 > m_s.size())
            return false;
        for (size_t i = from; i < from + 3; ++i)
            if (!std::isdigit(static_cast<unsigned char>(m_s[i])))
                return false;
        return true;
    }

    Value word()
    {
        size_t j = m_i;
        while (j < m_s.size() && (std::isalnum(static_cast<unsigned char>(m_s[j])) || m_s[j] == '_'))
            ++j;
        const std::string name = lowered(m_s.substr(m_i, j - m_i));
        m_i = j;
        if (name == "pi")
            return {M_PI, false};
        if (name == "tau")
            return {2 * M_PI, false};
        if (name == "e")
            return {M_E, false};
        static const std::map<std::string, double (*)(double)> fns = {
                {"sqrt", [](double x) { return std::sqrt(x); }}, {"cbrt", [](double x) { return std::cbrt(x); }},
                {"sin", [](double x) { return std::sin(x); }},   {"cos", [](double x) { return std::cos(x); }},
                {"tan", [](double x) { return std::tan(x); }},   {"asin", [](double x) { return std::asin(x); }},
                {"acos", [](double x) { return std::acos(x); }}, {"atan", [](double x) { return std::atan(x); }},
                {"ln", [](double x) { return std::log(x); }},    {"log", [](double x) { return std::log10(x); }},
                {"log10", [](double x) { return std::log10(x); }}, {"log2", [](double x) { return std::log2(x); }},
                {"exp", [](double x) { return std::exp(x); }},   {"abs", [](double x) { return std::fabs(x); }},
                {"floor", [](double x) { return std::floor(x); }}, {"ceil", [](double x) { return std::ceil(x); }},
                {"round", [](double x) { return std::round(x); }},
        };
        auto it = fns.find(name);
        if (it == fns.end()) {
            m_bad = true;
            return {};
        }
        m_operator = true;
        skip();
        if (!eat('(')) {
            m_bad = true;
            return {};
        }
        Value arg = expression();
        if (!eat(')'))
            m_bad = true;
        return {it->second(arg.v), false};
    }
};

// ---- Units -----------------------------------------------------------------

struct Unit {
    const char *name; // canonical display
    const char *group;
    double toBase; // multiply to get the group's base unit
    std::vector<const char *> aliases;
};

const std::vector<Unit> &units()
{
    static const std::vector<Unit> u = {
            // length: metre
            {"m", "length", 1, {"m", "meter", "meters", "metre", "metres"}},
            {"km", "length", 1000, {"km", "kilometer", "kilometers", "kilometre", "kilometres", "k"}},
            {"cm", "length", 0.01, {"cm", "centimeter", "centimeters", "centimetre", "centimetres"}},
            {"mm", "length", 0.001, {"mm", "millimeter", "millimeters", "millimetre", "millimetres"}},
            {"mi", "length", 1609.344, {"mi", "mile", "miles"}},
            {"yd", "length", 0.9144, {"yd", "yard", "yards"}},
            {"ft", "length", 0.3048, {"ft", "foot", "feet", "'"}},
            {"in", "length", 0.0254, {"inch", "inches", "\""}},
            {"nmi", "length", 1852, {"nmi", "nautical mile", "nautical miles"}},
            // mass: kilogram
            {"kg", "mass", 1, {"kg", "kgs", "kilogram", "kilograms", "kilo", "kilos"}},
            {"g", "mass", 0.001, {"g", "gram", "grams"}},
            {"mg", "mass", 1e-6, {"mg", "milligram", "milligrams"}},
            {"lb", "mass", 0.45359237, {"lb", "lbs", "pound", "pounds"}},
            {"oz", "mass", 0.028349523125, {"oz", "ounce", "ounces"}},
            {"st", "mass", 6.35029318, {"st", "stone", "stones"}},
            {"t", "mass", 1000, {"t", "tonne", "tonnes", "metric ton", "metric tons"}},
            // volume: litre
            {"L", "volume", 1, {"l", "liter", "liters", "litre", "litres"}},
            {"mL", "volume", 0.001, {"ml", "milliliter", "milliliters", "millilitre", "millilitres"}},
            {"gal", "volume", 3.785411784, {"gal", "gallon", "gallons"}},
            {"qt", "volume", 0.946352946, {"qt", "quart", "quarts"}},
            {"pt", "volume", 0.473176473, {"pint", "pints"}},
            {"cup", "volume", 0.2365882365, {"cup", "cups"}},
            {"fl oz", "volume", 0.0295735295625, {"floz", "fl oz", "fluid ounce", "fluid ounces"}},
            {"tbsp", "volume", 0.01478676478125, {"tbsp", "tablespoon", "tablespoons"}},
            {"tsp", "volume", 0.00492892159375, {"tsp", "teaspoon", "teaspoons"}},
            // time: second
            {"s", "time", 1, {"s", "sec", "secs", "second", "seconds"}},
            {"ms", "time", 0.001, {"ms", "millisecond", "milliseconds"}},
            {"min", "time", 60, {"min", "mins", "minute", "minutes"}},
            {"h", "time", 3600, {"h", "hr", "hrs", "hour", "hours"}},
            {"d", "time", 86400, {"d", "day", "days"}},
            {"wk", "time", 604800, {"wk", "wks", "week", "weeks"}},
            {"yr", "time", 31557600, {"yr", "yrs", "year", "years"}},
            // speed: m/s
            {"m/s", "speed", 1, {"m/s", "mps"}},
            {"km/h", "speed", 1000.0 / 3600, {"km/h", "kmh", "kph", "kmph"}},
            {"mph", "speed", 0.44704, {"mph", "mi/h"}},
            {"kn", "speed", 1852.0 / 3600, {"kn", "kt", "knot", "knots"}},
            // data: byte
            {"B", "data", 1, {"byte", "bytes"}},
            {"KB", "data", 1e3, {"kb", "kilobyte", "kilobytes"}},
            {"MB", "data", 1e6, {"mb", "megabyte", "megabytes"}},
            {"GB", "data", 1e9, {"gb", "gigabyte", "gigabytes"}},
            {"TB", "data", 1e12, {"tb", "terabyte", "terabytes"}},
            {"KiB", "data", 1024.0, {"kib", "kibibyte", "kibibytes"}},
            {"MiB", "data", 1048576.0, {"mib", "mebibyte", "mebibytes"}},
            {"GiB", "data", 1073741824.0, {"gib", "gibibyte", "gibibytes"}},
            {"TiB", "data", 1099511627776.0, {"tib", "tebibyte", "tebibytes"}},
            // area: m²
            {"m²", "area", 1, {"m2", "sqm", "sq m", "square meter", "square meters", "square metre", "square metres"}},
            {"km²", "area", 1e6, {"km2", "sq km", "square kilometer", "square kilometers"}},
            {"ha", "area", 10000, {"ha", "hectare", "hectares"}},
            {"acre", "area", 4046.8564224, {"acre", "acres", "ac"}},
            {"ft²", "area", 0.09290304, {"ft2", "sqft", "sq ft", "square foot", "square feet"}},
            // temperature handled separately
            {"°C", "temp", 1, {"c", "°c", "celsius", "degc", "deg c"}},
            {"°F", "temp", 1, {"f", "°f", "fahrenheit", "degf", "deg f"}},
            {"K", "temp", 1, {"k", "kelvin", "°k"}},
    };
    return u;
}

std::vector<const Unit *> findUnits(std::string name)
{
    name = lowered(trimmed(name));
    std::vector<const Unit *> found;
    if (name.empty())
        return found;
    for (const Unit &u : units())
        for (const char *a : u.aliases)
            if (name == a) {
                found.push_back(&u);
                break;
            }
    return found;
}

double toKelvin(const Unit &u, double v)
{
    const std::string n = u.name;
    if (n == "°C")
        return v + 273.15;
    if (n == "°F")
        return (v - 32) * 5.0 / 9.0 + 273.15;
    return v;
}
double fromKelvin(const Unit &u, double k)
{
    const std::string n = u.name;
    if (n == "°C")
        return k - 273.15;
    if (n == "°F")
        return (k - 273.15) * 9.0 / 5.0 + 32;
    return k;
}

// Splits "<amount> <unit> (to|in|as|into|->|=>) <unit>"; false when it is not that shape.
bool splitConversion(const std::string &q, std::string &left, std::string &to)
{
    const std::string l = lowered(q);
    static const char *seps[] = {" to ", " in ", " as ", " into ", "->", "=>", "→"};
    size_t best = std::string::npos, len = 0;
    for (const char *s : seps) {
        const size_t p = l.find(s);
        if (p != std::string::npos && (best == std::string::npos || p < best)) {
            best = p;
            len = std::char_traits<char>::length(s);
        }
    }
    if (best == std::string::npos)
        return false;
    left = trimmed(q.substr(0, best));
    to = trimmed(q.substr(best + len));
    return !left.empty() && !to.empty();
}

// "5 km", "5km", "-3.5 degrees f": the amount and the unit text.
bool splitAmountUnit(const std::string &s, std::string &amount, std::string &unit)
{
    size_t i = 0;
    if (i < s.size() && (s[i] == '-' || s[i] == '+'))
        ++i;
    size_t digitsStart = i;
    while (i < s.size() && (std::isdigit(static_cast<unsigned char>(s[i])) || s[i] == '.' || s[i] == ',' || s[i] == '_'))
        ++i;
    if (i == digitsStart)
        return false;
    amount = s.substr(0, i);
    unit = trimmed(s.substr(i));
    if (unit.rfind("degrees ", 0) == 0)
        unit = trimmed(unit.substr(8));
    else if (unit.rfind("degree ", 0) == 0)
        unit = trimmed(unit.substr(7));
    else if (unit.rfind("deg ", 0) == 0)
        unit = trimmed(unit.substr(4));
    return !unit.empty();
}

std::optional<CalcResult> convert(const std::string &query)
{
    std::string left, toText;
    if (!splitConversion(query, left, toText))
        return std::nullopt;
    std::string amountText, fromText;
    if (!splitAmountUnit(left, amountText, fromText))
        return std::nullopt;
    const Unit *from = nullptr, *to = nullptr;
    for (const Unit *f : findUnits(fromText))
        for (const Unit *t : findUnits(toText))
            if (!from && std::string(f->group) == t->group) {
                from = f;
                to = t;
            }
    if (!from)
        return std::nullopt;
    std::string clean;
    for (char c : amountText)
        if (c != ',' && c != '_')
            clean += c;
    char *end = nullptr;
    const double amount = std::strtod(clean.c_str(), &end);
    if (end == clean.c_str())
        return std::nullopt;
    double out;
    if (std::string(from->group) == "temp")
        out = fromKelvin(*to, toKelvin(*from, amount));
    else
        out = amount * from->toBase / to->toBase;
    CalcResult r;
    r.conversion = true;
    r.number = out;
    r.value = formatNumber(out) + " " + to->name;
    r.expression = formatNumber(amount) + " " + from->name + " to " + to->name;
    return r;
}

} // namespace

std::string formatNumber(double v)
{
    if (v == 0)
        return "0";
    if (std::fabs(v) >= 1e15 || std::fabs(v) < 1e-7) {
        char buf[48];
        std::snprintf(buf, sizeof buf, "%.8g", v);
        return buf;
    }
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.10g", v);
    std::string s = buf;
    if (s.find('e') != std::string::npos) {
        std::snprintf(buf, sizeof buf, "%.0f", v);
        s = buf;
    }
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0')
            s.pop_back();
        if (!s.empty() && s.back() == '.')
            s.pop_back();
    }
    if (s == "-0")
        s = "0";
    return s;
}

std::optional<CalcResult> evaluate(const std::string &queryIn)
{
    const std::string query = trimmed(queryIn);
    if (query.empty() || query.size() > 120)
        return std::nullopt;
    bool hasDigit = false;
    for (char c : query)
        if (std::isdigit(static_cast<unsigned char>(c)))
            hasDigit = true;
    const std::string l = lowered(query);
    if (!hasDigit && l.find("pi") == std::string::npos && l != "e" && l.find("tau") == std::string::npos)
        return std::nullopt;
    if (auto c = convert(query))
        return c;
    Parser parser(query);
    double v = 0;
    if (!parser.parse(v) || !parser.usedOperator())
        return std::nullopt;
    CalcResult r;
    r.number = v;
    r.value = formatNumber(v);
    r.expression = query;
    return r;
}

} // namespace cutefish::shell::spotlight
