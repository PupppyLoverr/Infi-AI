// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/island/island_widget_data.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>

namespace cutefish::shell::island {

// ---- Calculator ----------------------------------------------------------------------------

namespace {

struct Parser {
    std::string s;
    size_t i = 0;
    std::string error;

    void ws()
    {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i])))
            ++i;
    }
    bool eat(char c)
    {
        ws();
        if (i < s.size() && s[i] == c) {
            ++i;
            return true;
        }
        return false;
    }
    bool fail(const std::string &why)
    {
        if (error.empty())
            error = why;
        return false;
    }

    // expr := term (('+'|'-') term)*
    bool expr(double &v)
    {
        if (!term(v))
            return false;
        for (;;) {
            if (eat('+')) {
                double r;
                if (!term(r))
                    return false;
                v += r;
            } else if (eat('-')) {
                double r;
                if (!term(r))
                    return false;
                v -= r;
            } else {
                return true;
            }
        }
    }
    // term := unary (('*'|'/'|'%'|implicit) unary)*
    bool term(double &v)
    {
        if (!unary(v))
            return false;
        for (;;) {
            ws();
            if (eat('*')) {
                double r;
                if (!unary(r))
                    return false;
                v *= r;
            } else if (eat('/')) {
                double r;
                if (!unary(r))
                    return false;
                if (r == 0)
                    return fail("Division by zero");
                v /= r;
            } else if (eat('%')) {
                double r;
                if (!unary(r))
                    return false;
                if (r == 0)
                    return fail("Division by zero");
                v = std::fmod(v, r);
            } else if (i < s.size() && (s[i] == '(' || std::isalpha(static_cast<unsigned char>(s[i])))) {
                double r; // 2pi, 3(4+1), 2sqrt(9)
                if (!unary(r))
                    return false;
                v *= r;
            } else {
                return true;
            }
        }
    }
    // unary := '-' unary | power
    bool unary(double &v)
    {
        if (eat('-')) {
            if (!unary(v))
                return false;
            v = -v;
            return true;
        }
        if (eat('+'))
            return unary(v);
        return power(v);
    }
    // power := primary ('^' unary)?   (right associative)
    bool power(double &v)
    {
        if (!primary(v))
            return false;
        if (eat('^')) {
            double r;
            if (!unary(r))
                return false;
            v = std::pow(v, r);
        }
        return true;
    }
    bool primary(double &v)
    {
        ws();
        if (i >= s.size())
            return fail("Incomplete expression");
        if (eat('(')) {
            if (!expr(v))
                return false;
            if (!eat(')'))
                return fail("Missing )");
            return true;
        }
        const char c = s[i];
        if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
            size_t start = i;
            while (i < s.size() && (std::isdigit(static_cast<unsigned char>(s[i])) || s[i] == '.' || s[i] == ','))
                ++i;
            if (i < s.size() && (s[i] == 'e' || s[i] == 'E') && i + 1 < s.size() &&
                (std::isdigit(static_cast<unsigned char>(s[i + 1])) ||
                 ((s[i + 1] == '-' || s[i + 1] == '+') && i + 2 < s.size() && std::isdigit(static_cast<unsigned char>(s[i + 2]))))) {
                i += 2;
                while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i])))
                    ++i;
            }
            std::string num = s.substr(start, i - start);
            num.erase(std::remove(num.begin(), num.end(), ','), num.end());
            if (std::count(num.begin(), num.end(), '.') > 1)
                return fail("Bad number");
            try {
                v = std::stod(num);
            } catch (...) {
                return fail("Bad number");
            }
            return true;
        }
        if (std::isalpha(static_cast<unsigned char>(c))) {
            size_t start = i;
            // Letters only, so √9 (sqrt9) reads as sqrt of 9; log2 is the one name with a digit.
            while (i < s.size() && std::isalpha(static_cast<unsigned char>(s[i])))
                ++i;
            std::string name = s.substr(start, i - start);
            if ((name == "log" || name == "LOG") && i < s.size() && s[i] == '2') {
                name += '2';
                ++i;
            }
            std::transform(name.begin(), name.end(), name.begin(), [](unsigned char x) { return char(std::tolower(x)); });
            if (name == "pi") {
                v = M_PI;
                return true;
            }
            if (name == "e") {
                v = M_E;
                return true;
            }
            double a;
            ws();
            if (i < s.size() && s[i] == '(') {
                if (!primary(a))
                    return false;
            } else if (!unary(a)) {
                return fail("Expected a value after " + name);
            }
            if (name == "sqrt") {
                if (a < 0)
                    return fail("Square root of a negative number");
                v = std::sqrt(a);
            } else if (name == "cbrt") {
                v = std::cbrt(a);
            } else if (name == "abs") {
                v = std::fabs(a);
            } else if (name == "round") {
                v = std::round(a);
            } else if (name == "floor") {
                v = std::floor(a);
            } else if (name == "ceil") {
                v = std::ceil(a);
            } else if (name == "exp") {
                v = std::exp(a);
            } else if (name == "ln") {
                if (a <= 0)
                    return fail("Logarithm of zero or less");
                v = std::log(a);
            } else if (name == "log") {
                if (a <= 0)
                    return fail("Logarithm of zero or less");
                v = std::log10(a);
            } else if (name == "log2") {
                if (a <= 0)
                    return fail("Logarithm of zero or less");
                v = std::log2(a);
            } else if (name == "sin") {
                v = std::sin(a);
            } else if (name == "cos") {
                v = std::cos(a);
            } else if (name == "tan") {
                v = std::tan(a);
            } else if (name == "asin") {
                v = std::asin(a);
            } else if (name == "acos") {
                v = std::acos(a);
            } else if (name == "atan") {
                v = std::atan(a);
            } else {
                return fail("Unknown function " + name);
            }
            return true;
        }
        return fail(std::string("Unexpected ") + c);
    }
};

std::string normaliseSymbols(std::string_view in)
{
    std::string s(in);
    const std::pair<const char *, const char *> map[] = {{"×", "*"}, {"÷", "/"}, {"−", "-"}, {"π", "pi"}, {"√", "sqrt"}};
    for (const auto &[from, to] : map) {
        size_t at = 0;
        while ((at = s.find(from, at)) != std::string::npos) {
            s.replace(at, std::strlen(from), to);
            at += std::strlen(to);
        }
    }
    return s;
}

} // namespace

std::optional<double> evaluate(std::string_view expr, std::string *error)
{
    Parser p;
    p.s = normaliseSymbols(expr);
    double v = 0;
    p.ws();
    if (p.s.find_first_not_of(" \t") == std::string::npos) {
        if (error)
            *error = "Empty";
        return std::nullopt;
    }
    if (!p.expr(v)) {
        if (error)
            *error = p.error.empty() ? "Not a calculation" : p.error;
        return std::nullopt;
    }
    p.ws();
    if (p.i != p.s.size()) {
        if (error)
            *error = std::string("Unexpected ") + p.s[p.i];
        return std::nullopt;
    }
    if (!std::isfinite(v)) {
        if (error)
            *error = "Too large";
        return std::nullopt;
    }
    return v;
}

std::string formatNumber(double v)
{
    if (!std::isfinite(v))
        return "—";
    if (v == 0)
        return "0";
    char buf[64];
    const double a = std::fabs(v);
    if (a >= 1e12 || a < 1e-6)
        snprintf(buf, sizeof buf, "%.6g", a);
    else
        snprintf(buf, sizeof buf, "%.10g", a);
    std::string s = buf;
    if (s.find('e') == std::string::npos && s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0')
            s.pop_back();
        if (!s.empty() && s.back() == '.')
            s.pop_back();
    }
    return (v < 0 ? "−" : "") + s;
}

// ---- Units ---------------------------------------------------------------------------------

const std::vector<Unit> &units()
{
    static const std::vector<Unit> list = {
            // Length, base metre.
            {"mm", "Millimetres", "Length", 0.001},
            {"cm", "Centimetres", "Length", 0.01},
            {"m", "Metres", "Length", 1},
            {"km", "Kilometres", "Length", 1000},
            {"in", "Inches", "Length", 0.0254},
            {"ft", "Feet", "Length", 0.3048},
            {"yd", "Yards", "Length", 0.9144},
            {"mi", "Miles", "Length", 1609.344},
            {"nmi", "Nautical miles", "Length", 1852},
            // Mass, base kilogram.
            {"mg", "Milligrams", "Mass", 1e-6},
            {"g", "Grams", "Mass", 0.001},
            {"kg", "Kilograms", "Mass", 1},
            {"t", "Tonnes", "Mass", 1000},
            {"oz", "Ounces", "Mass", 0.028349523125},
            {"lb", "Pounds", "Mass", 0.45359237},
            {"st", "Stone", "Mass", 6.35029318},
            // Temperature, base kelvin: K = value * factor + offset.
            {"c", "Celsius", "Temperature", 1, 273.15},
            {"f", "Fahrenheit", "Temperature", 5.0 / 9.0, 273.15 - 32 * 5.0 / 9.0},
            {"k", "Kelvin", "Temperature", 1, 0},
            // Volume, base litre.
            {"ml", "Millilitres", "Volume", 0.001},
            {"l", "Litres", "Volume", 1},
            {"tsp", "Teaspoons", "Volume", 0.00492892159375},
            {"tbsp", "Tablespoons", "Volume", 0.01478676478125},
            {"cup", "Cups (US)", "Volume", 0.2365882365},
            {"floz", "Fluid ounces (US)", "Volume", 0.0295735295625},
            {"pt", "Pints (US)", "Volume", 0.473176473},
            {"qt", "Quarts (US)", "Volume", 0.946352946},
            {"gal", "Gallons (US)", "Volume", 3.785411784},
            {"m3", "Cubic metres", "Volume", 1000},
            // Speed, base metres per second.
            {"m/s", "Metres per second", "Speed", 1},
            {"km/h", "Kilometres per hour", "Speed", 1 / 3.6},
            {"mph", "Miles per hour", "Speed", 0.44704},
            {"kn", "Knots", "Speed", 1852.0 / 3600.0},
            // Data, base byte.
            {"bit", "Bits", "Data", 0.125},
            {"b", "Bytes", "Data", 1},
            {"kb", "Kilobytes", "Data", 1e3},
            {"mb", "Megabytes", "Data", 1e6},
            {"gb", "Gigabytes", "Data", 1e9},
            {"tb", "Terabytes", "Data", 1e12},
            {"kib", "Kibibytes", "Data", 1024.0},
            {"mib", "Mebibytes", "Data", 1048576.0},
            {"gib", "Gibibytes", "Data", 1073741824.0},
            {"tib", "Tebibytes", "Data", 1099511627776.0},
            // Time, base second.
            {"ms", "Milliseconds", "Time", 0.001},
            {"s", "Seconds", "Time", 1},
            {"min", "Minutes", "Time", 60},
            {"h", "Hours", "Time", 3600},
            {"d", "Days", "Time", 86400},
            {"wk", "Weeks", "Time", 604800},
            // Area, base square metre.
            {"m2", "Square metres", "Area", 1},
            {"km2", "Square kilometres", "Area", 1e6},
            {"ft2", "Square feet", "Area", 0.09290304},
            {"ac", "Acres", "Area", 4046.8564224},
            {"ha", "Hectares", "Area", 1e4},
    };
    return list;
}

const std::vector<std::string> &unitCategories()
{
    static const std::vector<std::string> list = {"Length", "Mass", "Temperature", "Volume", "Speed", "Data", "Time", "Area"};
    return list;
}

const Unit *findUnit(std::string_view idOrAlias)
{
    std::string key(idOrAlias);
    std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    while (!key.empty() && key.back() == '.')
        key.pop_back();
    static const std::map<std::string, std::string> aliases = {
            {"millimetre", "mm"}, {"millimetres", "mm"}, {"millimeter", "mm"}, {"millimeters", "mm"},
            {"centimetre", "cm"}, {"centimetres", "cm"}, {"centimeter", "cm"}, {"centimeters", "cm"},
            {"metre", "m"}, {"metres", "m"}, {"meter", "m"}, {"meters", "m"},
            {"kilometre", "km"}, {"kilometres", "km"}, {"kilometer", "km"}, {"kilometers", "km"},
            {"inch", "in"}, {"inches", "in"}, {"\"", "in"}, {"foot", "ft"}, {"feet", "ft"}, {"'", "ft"},
            {"yard", "yd"}, {"yards", "yd"}, {"mile", "mi"}, {"miles", "mi"},
            {"gram", "g"}, {"grams", "g"}, {"kilogram", "kg"}, {"kilograms", "kg"}, {"kgs", "kg"},
            {"tonne", "t"}, {"tonnes", "t"}, {"ounce", "oz"}, {"ounces", "oz"},
            {"pound", "lb"}, {"pounds", "lb"}, {"lbs", "lb"}, {"stone", "st"},
            {"°c", "c"}, {"celsius", "c"}, {"°f", "f"}, {"fahrenheit", "f"}, {"kelvin", "k"},
            {"litre", "l"}, {"litres", "l"}, {"liter", "l"}, {"liters", "l"}, {"millilitre", "ml"}, {"millilitres", "ml"},
            {"cups", "cup"}, {"gallon", "gal"}, {"gallons", "gal"}, {"pint", "pt"}, {"pints", "pt"},
            {"quart", "qt"}, {"quarts", "qt"},
            {"kph", "km/h"}, {"kmh", "km/h"}, {"knots", "kn"}, {"knot", "kn"}, {"mps", "m/s"},
            {"bits", "bit"}, {"byte", "b"}, {"bytes", "b"},
            {"sec", "s"}, {"secs", "s"}, {"second", "s"}, {"seconds", "s"}, {"mins", "min"}, {"minute", "min"},
            {"minutes", "min"}, {"hr", "h"}, {"hrs", "h"}, {"hour", "h"}, {"hours", "h"}, {"day", "d"},
            {"days", "d"}, {"week", "wk"}, {"weeks", "wk"},
            {"acre", "ac"}, {"acres", "ac"}, {"hectare", "ha"}, {"hectares", "ha"}, {"sqm", "m2"}, {"m²", "m2"},
            {"km²", "km2"}, {"sqft", "ft2"}, {"ft²", "ft2"}, {"m³", "m3"},
    };
    if (auto it = aliases.find(key); it != aliases.end())
        key = it->second;
    for (const auto &u : units())
        if (u.id == key)
            return &u;
    return nullptr;
}

std::optional<double> convertValue(double value, const Unit &from, const Unit &to)
{
    if (from.category != to.category)
        return std::nullopt;
    const double base = value * from.factor + from.offset;
    return (base - to.offset) / to.factor;
}

std::optional<std::string> convertQuery(std::string_view query)
{
    std::string q(query);
    std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    // "<number> <unit> (to|in|as|=) <unit>"
    size_t sep = std::string::npos, sepLen = 0;
    for (const char *word : {" to ", " in ", " as ", " = ", " into "}) {
        const size_t at = q.rfind(word);
        if (at != std::string::npos && (sep == std::string::npos || at > sep)) {
            sep = at;
            sepLen = std::strlen(word);
        }
    }
    if (sep == std::string::npos)
        return std::nullopt;
    std::string left = q.substr(0, sep), right = q.substr(sep + sepLen);
    auto trim = [](std::string &s) {
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
            s.erase(s.begin());
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
            s.pop_back();
    };
    trim(left);
    trim(right);
    // The number is the longest leading part that evaluates; the unit is the rest.
    size_t cut = left.size();
    while (cut > 0 && !std::isdigit(static_cast<unsigned char>(left[cut - 1])) && left[cut - 1] != ')' && left[cut - 1] != '.')
        --cut;
    std::string num = left.substr(0, cut), unit = left.substr(cut);
    trim(num);
    trim(unit);
    if (num.empty() || unit.empty())
        return std::nullopt;
    const auto value = evaluate(num);
    const Unit *from = findUnit(unit), *to = findUnit(right);
    if (!value || !from || !to)
        return std::nullopt;
    const auto out = convertValue(*value, *from, *to);
    if (!out)
        return std::nullopt;
    return formatNumber(*out) + " " + to->id;
}

// ---- Timers, stopwatch, alarms -------------------------------------------------------------

namespace {

std::vector<std::string> fields(std::string_view line)
{
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == '\t') {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    out.push_back(cur);
    return out;
}

std::string clean(const std::string &s)
{
    std::string out;
    for (char c : s)
        out += c == '\t' || c == '\n' || c == '\r' ? ' ' : c;
    return out;
}

int64_t toInt(const std::string &s, int64_t fallback = 0)
{
    try {
        return std::stoll(s);
    } catch (...) {
        return fallback;
    }
}

} // namespace

std::string serializeClock(const ClockState &state)
{
    std::ostringstream out;
    out << "# nexiloop notch clock: timers, alarms and the stopwatch\n";
    for (const auto &t : state.timers)
        out << "timer\t" << t.id << '\t' << t.duration << '\t' << (long long)t.endsAt << '\t' << t.remaining << '\t'
            << (t.fired ? 1 : 0) << '\t' << clean(t.label) << '\n';
    for (const auto &a : state.alarms)
        out << "alarm\t" << a.id << '\t' << a.hour << '\t' << a.minute << '\t' << a.days << '\t' << (a.enabled ? 1 : 0)
            << '\t' << clean(a.lastFired) << '\t' << clean(a.label) << '\n';
    const auto &sw = state.stopwatch;
    out << "stopwatch\t" << (sw.running ? 1 : 0) << '\t' << sw.startedMs << '\t' << sw.accumulatedMs;
    for (int64_t lap : sw.laps)
        out << '\t' << lap;
    out << '\n';
    return out.str();
}

ClockState parseClock(std::string_view text)
{
    ClockState st;
    std::istringstream in {std::string(text)};
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#')
            continue;
        const auto f = fields(line);
        if (f[0] == "timer" && f.size() >= 7) {
            ClockTimer t;
            t.id = toInt(f[1]);
            t.duration = int(std::max<int64_t>(1, toInt(f[2])));
            t.endsAt = time_t(toInt(f[3]));
            t.remaining = int(std::max<int64_t>(0, toInt(f[4])));
            t.fired = toInt(f[5]) != 0;
            t.label = f[6];
            st.timers.push_back(t);
        } else if (f[0] == "alarm" && f.size() >= 8) {
            Alarm a;
            a.id = toInt(f[1]);
            a.hour = int(std::clamp<int64_t>(toInt(f[2]), 0, 23));
            a.minute = int(std::clamp<int64_t>(toInt(f[3]), 0, 59));
            a.days = int(toInt(f[4]) & 0x7F);
            a.enabled = toInt(f[5]) != 0;
            a.lastFired = f[6];
            a.label = f[7];
            st.alarms.push_back(a);
        } else if (f[0] == "stopwatch" && f.size() >= 4) {
            st.stopwatch.running = toInt(f[1]) != 0;
            st.stopwatch.startedMs = toInt(f[2]);
            st.stopwatch.accumulatedMs = std::max<int64_t>(0, toInt(f[3]));
            for (size_t i = 4; i < f.size(); ++i)
                if (!f[i].empty())
                    st.stopwatch.laps.push_back(toInt(f[i]));
        }
    }
    return st;
}

int timerRemaining(const ClockTimer &t, time_t now)
{
    if (t.endsAt == 0)
        return t.remaining;
    return int(std::max<time_t>(0, t.endsAt - now));
}

std::string minuteKey(time_t t)
{
    std::tm tm {};
    localtime_r(&t, &tm);
    char buf[32];
    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M", &tm);
    return buf;
}

time_t nextAlarm(const Alarm &a, time_t now)
{
    if (!a.enabled)
        return 0;
    std::tm tm {};
    localtime_r(&now, &tm);
    for (int add = 0; add < 8; ++add) {
        std::tm d = tm;
        d.tm_mday += add;
        d.tm_hour = a.hour;
        d.tm_min = a.minute;
        d.tm_sec = 0;
        d.tm_isdst = -1;
        const time_t t = mktime(&d);
        if (t <= now)
            continue;
        if (a.days == 0 || (a.days & (1 << d.tm_wday)))
            return t;
    }
    return 0;
}

bool alarmDue(const Alarm &a, time_t now)
{
    if (!a.enabled)
        return false;
    std::tm tm {};
    localtime_r(&now, &tm);
    if (tm.tm_hour != a.hour || tm.tm_min != a.minute)
        return false;
    if (a.days != 0 && !(a.days & (1 << tm.tm_wday)))
        return false;
    return a.lastFired != minuteKey(now);
}

std::string alarmDays(int days)
{
    if (days == 0)
        return "Once";
    if (days == 0x7F)
        return "Every day";
    if (days == 0x3E)
        return "Weekdays";
    if (days == 0x41)
        return "Weekends";
    static const char *names[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    std::string out;
    for (int i = 1; i <= 7; ++i) { // Monday first
        const int d = i % 7;
        if (days & (1 << d))
            out += (out.empty() ? "" : " ") + std::string(names[d]);
    }
    return out;
}

std::string stopwatchText(int64_t ms)
{
    ms = std::max<int64_t>(0, ms);
    const int64_t h = ms / 3600000, m = (ms / 60000) % 60, s = (ms / 1000) % 60, cs = (ms / 10) % 100;
    char buf[32];
    if (h > 0)
        snprintf(buf, sizeof buf, "%lld:%02lld:%02lld", (long long)h, (long long)m, (long long)s);
    else
        snprintf(buf, sizeof buf, "%02lld:%02lld.%02lld", (long long)m, (long long)s, (long long)cs);
    return buf;
}

// ---- World clock ---------------------------------------------------------------------------

ZoneTime zoneTime(const std::string &tz, time_t now)
{
    ZoneTime out;
    try {
        const std::chrono::time_zone *zone = std::chrono::locate_zone(tz);
        const auto sys = std::chrono::sys_seconds {std::chrono::seconds {now}};
        const std::chrono::sys_info info = zone->get_info(sys);
        out.offsetMinutes = int(info.offset.count() / 60);
        out.abbrev = info.abbrev;
    } catch (...) {
        return out;
    }
    const time_t shifted = now + time_t(out.offsetMinutes) * 60;
    std::tm z {};
    gmtime_r(&shifted, &z);
    std::tm local {};
    localtime_r(&now, &local);
    out.hour = z.tm_hour;
    out.minute = z.tm_min;
    const int zDay = (z.tm_year + 1900) * 400 + z.tm_yday, lDay = (local.tm_year + 1900) * 400 + local.tm_yday;
    out.dayDiff = zDay > lDay ? 1 : zDay < lDay ? -1 : 0;
    out.valid = true;
    return out;
}

std::string zoneCity(const std::string &tz)
{
    std::string city = tz.substr(tz.rfind('/') == std::string::npos ? 0 : tz.rfind('/') + 1);
    std::replace(city.begin(), city.end(), '_', ' ');
    return city;
}

const std::vector<std::string> &commonZones()
{
    static const std::vector<std::string> zones = {
            "Pacific/Honolulu",    "America/Anchorage",   "America/Los_Angeles", "America/Denver",
            "America/Chicago",     "America/New_York",    "America/Toronto",     "America/Sao_Paulo",
            "Europe/London",       "Europe/Dublin",       "Europe/Paris",        "Europe/Berlin",
            "Europe/Madrid",       "Europe/Rome",         "Europe/Stockholm",    "Europe/Athens",
            "Europe/Istanbul",     "Europe/Moscow",       "Africa/Cairo",        "Africa/Johannesburg",
            "Africa/Lagos",        "Asia/Dubai",          "Asia/Karachi",        "Asia/Kolkata",
            "Asia/Dhaka",          "Asia/Bangkok",        "Asia/Jakarta",        "Asia/Singapore",
            "Asia/Hong_Kong",      "Asia/Shanghai",       "Asia/Taipei",         "Asia/Seoul",
            "Asia/Tokyo",          "Australia/Perth",     "Australia/Adelaide",  "Australia/Brisbane",
            "Australia/Sydney",    "Australia/Melbourne", "Australia/Hobart",    "Pacific/Auckland",
    };
    return zones;
}

std::string offsetText(int minutes)
{
    if (minutes == 0)
        return "Same time";
    const int a = std::abs(minutes);
    std::string s = minutes > 0 ? "+" : "−";
    s += std::to_string(a / 60);
    if (a % 60)
        s += ":" + std::string(a % 60 < 10 ? "0" : "") + std::to_string(a % 60);
    return s + "h";
}

// ---- Reminders -----------------------------------------------------------------------------

std::string serializeReminders(const std::vector<Reminder> &list)
{
    std::ostringstream out;
    out << "# nexiloop notch reminders: id, due, done, notified, text\n";
    for (const auto &r : list)
        out << r.id << '\t' << (long long)r.due << '\t' << (r.done ? 1 : 0) << '\t' << (r.notified ? 1 : 0) << '\t'
            << clean(r.text) << '\n';
    return out.str();
}

std::vector<Reminder> parseReminders(std::string_view text)
{
    std::vector<Reminder> out;
    std::istringstream in {std::string(text)};
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#')
            continue;
        const auto f = fields(line);
        if (f.size() < 5 || f[4].empty())
            continue;
        Reminder r;
        r.id = toInt(f[0]);
        r.due = time_t(toInt(f[1]));
        r.done = toInt(f[2]) != 0;
        r.notified = toInt(f[3]) != 0;
        r.text = f[4];
        out.push_back(r);
    }
    return out;
}

namespace {

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

// "5pm", "5:30pm", "17:30", "9" (with "at" before it): hour and minute.
bool clockTime(const std::string &w, int &h, int &m)
{
    std::string s = lower(w);
    bool pm = false, am = false;
    if (s.size() > 2 && (s.compare(s.size() - 2, 2, "pm") == 0 || s.compare(s.size() - 2, 2, "am") == 0)) {
        pm = s[s.size() - 2] == 'p';
        am = !pm;
        s = s.substr(0, s.size() - 2);
    }
    const auto colon = s.find_first_of(":.");
    try {
        size_t used = 0;
        h = std::stoi(s.substr(0, colon), &used);
        if (used != (colon == std::string::npos ? s.size() : colon))
            return false;
        m = 0;
        if (colon != std::string::npos) {
            const std::string mm = s.substr(colon + 1);
            if (mm.size() != 2 || !std::isdigit(static_cast<unsigned char>(mm[0])) || !std::isdigit(static_cast<unsigned char>(mm[1])))
                return false;
            m = std::stoi(mm);
        }
    } catch (...) {
        return false;
    }
    if (pm && h < 12)
        h += 12;
    if (am && h == 12)
        h = 0;
    return h >= 0 && h < 24 && m >= 0 && m < 60;
}

} // namespace

void parseReminderText(const std::string &input, time_t now, std::string &title, time_t &due)
{
    std::vector<std::string> words;
    {
        std::istringstream in(input);
        std::string w;
        while (in >> w)
            words.push_back(w);
    }
    due = 0;
    std::vector<bool> used(words.size(), false);
    int dayAdd = -1, hour = -1, minute = 0;
    long relSeconds = -1;
    for (size_t i = 0; i < words.size(); ++i) {
        const std::string w = lower(words[i]);
        if (w == "today" || w == "tonight") {
            dayAdd = 0;
            used[i] = true;
            if (w == "tonight" && hour < 0) {
                hour = 20;
                minute = 0;
            }
        } else if (w == "tomorrow") {
            dayAdd = 1;
            used[i] = true;
        } else if ((w == "at" || w == "@") && i + 1 < words.size()) {
            int h, m;
            if (clockTime(words[i + 1], h, m)) {
                hour = h;
                minute = m;
                used[i] = used[i + 1] = true;
                ++i;
            } else if (i + 2 < words.size() && clockTime(words[i + 1] + lower(words[i + 2]), h, m)) {
                hour = h; // "at 5 pm"
                minute = m;
                used[i] = used[i + 1] = used[i + 2] = true;
                i += 2;
            }
        } else if (w == "in" && i + 2 < words.size()) {
            long n = 0;
            try {
                size_t k = 0;
                n = std::stol(words[i + 1], &k);
                if (k != words[i + 1].size())
                    continue;
            } catch (...) {
                continue;
            }
            const std::string u = lower(words[i + 2]);
            long mult = 0;
            if (u.rfind("sec", 0) == 0 || u == "s")
                mult = 1;
            else if (u.rfind("min", 0) == 0 || u == "m")
                mult = 60;
            else if (u.rfind("hour", 0) == 0 || u.rfind("hr", 0) == 0 || u == "h")
                mult = 3600;
            else if (u.rfind("day", 0) == 0 || u == "d")
                mult = 86400;
            if (mult > 0 && n >= 0) {
                relSeconds = n * mult;
                used[i] = used[i + 1] = used[i + 2] = true;
                i += 2;
            }
        } else {
            int h, m;
            const bool ampm = w.size() > 2 && (w.compare(w.size() - 2, 2, "am") == 0 || w.compare(w.size() - 2, 2, "pm") == 0);
            if (ampm && clockTime(w, h, m)) {
                hour = h; // "call mum 5pm"
                minute = m;
                used[i] = true;
            }
        }
    }
    if (relSeconds >= 0) {
        due = now + relSeconds;
    } else if (hour >= 0 || dayAdd >= 0) {
        std::tm tm {};
        localtime_r(&now, &tm);
        tm.tm_mday += std::max(0, dayAdd);
        tm.tm_hour = hour >= 0 ? hour : 9;
        tm.tm_min = hour >= 0 ? minute : 0;
        tm.tm_sec = 0;
        tm.tm_isdst = -1;
        due = mktime(&tm);
        if (dayAdd < 0 && due <= now)
            due += 86400; // a time already gone today means tomorrow
    }
    title.clear();
    for (size_t i = 0; i < words.size(); ++i)
        if (!used[i])
            title += (title.empty() ? "" : " ") + words[i];
    // A dangling "to" or "at" left over ("remind me to …").
    for (const char *lead : {"remind me to ", "remind me ", "to "})
        if (lower(title).rfind(lead, 0) == 0)
            title = title.substr(std::strlen(lead));
    if (title.empty())
        title = input;
}

// ---- Network -------------------------------------------------------------------------------

std::vector<std::string> splitNmcli(std::string_view line)
{
    std::vector<std::string> out;
    std::string cur;
    for (size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (c == '\\' && i + 1 < line.size()) {
            cur += line[++i];
        } else if (c == ':') {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    out.push_back(cur);
    return out;
}

std::vector<WifiNetwork> parseNmcliWifi(std::string_view out)
{
    std::vector<WifiNetwork> list;
    std::istringstream in {std::string(out)};
    std::string line;
    while (std::getline(in, line)) {
        const auto f = splitNmcli(line);
        if (f.size() < 4 || f[1].empty())
            continue;
        WifiNetwork n;
        n.active = f[0] == "yes" || f[0] == "*";
        n.ssid = f[1];
        n.signal = int(std::clamp<int64_t>(toInt(f[2]), 0, 100));
        n.security = f[3];
        // One row per name: the active one, else the strongest.
        auto it = std::find_if(list.begin(), list.end(), [&](const WifiNetwork &x) { return x.ssid == n.ssid; });
        if (it == list.end())
            list.push_back(n);
        else if (n.active || (!it->active && n.signal > it->signal))
            *it = n;
    }
    std::stable_sort(list.begin(), list.end(), [](const WifiNetwork &a, const WifiNetwork &b) {
        return a.active != b.active ? a.active : a.signal > b.signal;
    });
    return list;
}

std::vector<NetDevice> parseNmcliDevices(std::string_view out)
{
    std::vector<NetDevice> list;
    std::istringstream in {std::string(out)};
    std::string line;
    while (std::getline(in, line)) {
        const auto f = splitNmcli(line);
        if (f.size() < 4 || f[0].empty())
            continue;
        list.push_back({f[0], f[1], f[2], f[3]});
    }
    return list;
}

NetCounters parseProcNetDev(std::string_view text)
{
    NetCounters c;
    std::istringstream in {std::string(text)};
    std::string line;
    while (std::getline(in, line)) {
        const auto colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        std::string name = line.substr(0, colon);
        name.erase(0, name.find_first_not_of(' '));
        if (name == "lo" || name.empty() || name.find('|') != std::string::npos)
            continue;
        std::istringstream nums(line.substr(colon + 1));
        uint64_t v[16] = {};
        int n = 0;
        while (n < 16 && nums >> v[n])
            ++n;
        if (n < 9)
            continue;
        c.rx += v[0];
        c.tx += v[8];
        c.valid = true;
    }
    return c;
}

std::string bitRate(double bytesPerSecond)
{
    const double bits = std::max(0.0, bytesPerSecond) * 8;
    char buf[32];
    if (bits >= 1e9)
        snprintf(buf, sizeof buf, "%.2f Gb/s", bits / 1e9);
    else if (bits >= 1e6)
        snprintf(buf, sizeof buf, "%.1f Mb/s", bits / 1e6);
    else if (bits >= 1e3)
        snprintf(buf, sizeof buf, "%.0f kb/s", bits / 1e3);
    else
        snprintf(buf, sizeof buf, "%.0f b/s", bits);
    return buf;
}

// ---- Battery and devices -------------------------------------------------------------------

std::vector<PowerDevice> parseUpowerDump(std::string_view out)
{
    std::vector<PowerDevice> list;
    std::istringstream in {std::string(out)};
    std::string line;
    PowerDevice cur;
    bool inDevice = false;
    std::string section;
    auto flush = [&] {
        if (inDevice && cur.percent >= 0 && cur.path.find("DisplayDevice") == std::string::npos && cur.kind != "line-power")
            list.push_back(cur);
        cur = PowerDevice {};
        section.clear();
    };
    while (std::getline(in, line)) {
        if (line.rfind("Device: ", 0) == 0) {
            flush();
            inDevice = true;
            cur.path = line.substr(8);
            continue;
        }
        if (line.rfind("Daemon:", 0) == 0) {
            flush();
            inDevice = false;
            continue;
        }
        if (!inDevice)
            continue;
        std::string t = line;
        t.erase(0, t.find_first_not_of(" \t"));
        if (t.empty())
            continue;
        const auto colon = t.find(':');
        if (colon == std::string::npos) {
            // A bare word starts a section: battery, mouse, keyboard, headset, line-power, ...
            section = t;
            if (cur.kind.empty() || cur.kind == "other")
                cur.kind = t == "battery" || t == "mouse" || t == "keyboard" || t == "headset" || t == "headphones" ||
                                           t == "phone" || t == "gaming-input" || t == "ups" || t == "line-power" ||
                                           t == "tablet" || t == "touchpad" || t == "pen"
                                   ? t
                                   : "other";
            continue;
        }
        std::string key = t.substr(0, colon), value = t.substr(colon + 1);
        value.erase(0, value.find_first_not_of(" \t"));
        while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back())))
            value.pop_back();
        if (key == "model")
            cur.model = value;
        else if (key == "vendor")
            cur.vendor = value;
        else if (key == "power supply")
            cur.powerSupply = value == "yes";
        else if (key == "state")
            cur.state = value;
        else if (key == "percentage") {
            try {
                cur.percent = std::stod(value);
            } catch (...) {
            }
        } else if (key == "time to empty" || key == "time to full")
            cur.timeLeft = value;
    }
    flush();
    // The machine's own battery first, then the rest by name.
    std::stable_sort(list.begin(), list.end(), [](const PowerDevice &a, const PowerDevice &b) {
        const bool ab = a.kind == "battery" && a.powerSupply, bb = b.kind == "battery" && b.powerSupply;
        return ab != bb ? ab : a.model < b.model;
    });
    return list;
}

// ---- Downloads -----------------------------------------------------------------------------

std::vector<DownloadEntry> parseDownloadsTsv(std::string_view text)
{
    std::vector<DownloadEntry> out;
    std::istringstream in {std::string(text)};
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#')
            continue;
        const auto f = fields(line);
        if (f.size() < 5)
            continue;
        DownloadEntry d;
        d.id = toInt(f[0]);
        d.state = f[1] == "running" || f[1] == "done" ? f[1] : "failed";
        d.bytes = toInt(f[2]);
        d.total = toInt(f[3]);
        d.path = f[4];
        d.url = f.size() > 5 ? f[5] : "";
        if (d.path.empty())
            continue;
        out.push_back(d);
    }
    std::stable_sort(out.begin(), out.end(), [](const DownloadEntry &a, const DownloadEntry &b) { return a.id > b.id; });
    return out;
}

// ---- Home dashboard ------------------------------------------------------------------------

std::vector<DashSlot> parseDashboard(std::string_view value)
{
    std::vector<DashSlot> out;
    std::string cur;
    auto push = [&] {
        std::string item;
        for (char c : cur)
            if (!std::isspace(static_cast<unsigned char>(c)))
                item += c;
        cur.clear();
        if (item.empty())
            return;
        DashSlot s;
        const auto colon = item.find(':');
        s.id = item.substr(0, colon);
        s.medium = colon != std::string::npos && (item.substr(colon + 1) == "m" || item.substr(colon + 1) == "medium");
        if (s.id.empty() || std::any_of(out.begin(), out.end(), [&](const DashSlot &x) { return x.id == s.id; }))
            return;
        if (dashUnits(out) + (s.medium ? 2 : 1) > kDashUnits)
            return;
        out.push_back(s);
    };
    for (char c : value) {
        if (c == ',')
            push();
        else
            cur += c;
    }
    push();
    return out;
}

std::string serializeDashboard(const std::vector<DashSlot> &slots)
{
    std::string out;
    for (const auto &s : slots)
        out += (out.empty() ? "" : ",") + s.id + (s.medium ? ":m" : "");
    return out;
}

int dashUnits(const std::vector<DashSlot> &slots)
{
    int n = 0;
    for (const auto &s : slots)
        n += s.medium ? 2 : 1;
    return n;
}

bool dashAdd(std::vector<DashSlot> &slots, const std::string &id, bool medium)
{
    if (id.empty() || std::any_of(slots.begin(), slots.end(), [&](const DashSlot &s) { return s.id == id; }))
        return false;
    if (dashUnits(slots) + (medium ? 2 : 1) > kDashUnits)
        return false;
    slots.push_back({id, medium});
    return true;
}

bool dashRemove(std::vector<DashSlot> &slots, size_t index)
{
    if (index >= slots.size() || slots.size() <= 1)
        return false;
    slots.erase(slots.begin() + long(index));
    return true;
}

bool dashMove(std::vector<DashSlot> &slots, size_t index, int by)
{
    const long to = long(index) + by;
    if (index >= slots.size() || to < 0 || to >= long(slots.size()) || by == 0)
        return false;
    const DashSlot s = slots[index];
    slots.erase(slots.begin() + long(index));
    slots.insert(slots.begin() + to, s);
    return true;
}

bool dashResize(std::vector<DashSlot> &slots, size_t index, bool medium)
{
    if (index >= slots.size() || slots[index].medium == medium)
        return false;
    if (medium && dashUnits(slots) + 1 > kDashUnits)
        return false;
    slots[index].medium = medium;
    return true;
}

} // namespace cutefish::shell::island
