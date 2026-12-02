// nexiloop: the weather file the desktop widget reads.

#include "shell/desktopwidgets/desktop_widgets.h"

#include <gtest/gtest.h>

namespace cutefish::shell {

TEST(DesktopWidgets, ParsesOpenMeteoReport)
{
    const std::string json = R"({"latitude":-37.8,"current_units":{"temperature_2m":"°C"},)"
                             R"("current":{"time":"2026-12-03T02:00","temperature_2m":17.4,"weather_code":3},)"
                             R"("daily":{"time":["2026-12-03"],"temperature_2m_max":[24.1],"temperature_2m_min":[12.6]},)"
                             R"("place":"Melbourne","updated":1796310000})";
    const auto report = parseWeather(json);
    ASSERT_TRUE(report);
    EXPECT_DOUBLE_EQ(report->temperature, 17.4);
    EXPECT_EQ(report->code, 3);
    EXPECT_DOUBLE_EQ(report->high, 24.1);
    EXPECT_DOUBLE_EQ(report->low, 12.6);
    EXPECT_EQ(report->place, "Melbourne");
    EXPECT_EQ(report->updated, 1796310000);
    EXPECT_EQ(weatherSummary(report->code), "Cloudy");
}

TEST(DesktopWidgets, RejectsReportsWithoutCurrentWeather)
{
    EXPECT_FALSE(parseWeather(""));
    EXPECT_FALSE(parseWeather(R"({"error":true,"reason":"bad"})"));
    EXPECT_EQ(weatherSummary(0), "Clear");
    EXPECT_EQ(weatherSummary(63), "Rain");
    EXPECT_EQ(weatherSummary(95), "Thunderstorm");
}

} // namespace cutefish::shell
