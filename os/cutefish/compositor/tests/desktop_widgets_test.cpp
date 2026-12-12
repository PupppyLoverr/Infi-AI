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

TEST(DesktopWidgets, ListsKnownWidgetsOnceInTheOrderGiven)
{
    EXPECT_EQ(desktopWidgetList("weather, system,bogus,weather,media"),
              (std::vector<std::string> {"weather", "system", "media"}));
    EXPECT_TRUE(desktopWidgetList("").empty());
    EXPECT_DOUBLE_EQ(desktopWidgetScale("small"), 0.85);
    EXPECT_DOUBLE_EQ(desktopWidgetScale("anything"), 1.0);
    EXPECT_DOUBLE_EQ(desktopWidgetScale("large"), 1.2);
}

TEST(DesktopWidgets, StartsANewColumnToTheLeftWhenTheScreenIsFull)
{
    const auto cards = layoutDesktopWidgets({"calendar", "weather", "system", "notes"}, 1.0, 520);
    ASSERT_EQ(cards.size(), 4u);
    EXPECT_EQ(cards[0], base::Rect(0, 0, 300, 236));
    EXPECT_EQ(cards[1], base::Rect(0, 250, 300, 128));
    EXPECT_EQ(cards[2], base::Rect(0, 392, 300, 128));
    EXPECT_EQ(cards[3], base::Rect(-314, 0, 300, 150));
    EXPECT_EQ(layoutDesktopWidgets({"battery"}, 1.2, 50).front(), base::Rect(0, 0, 360, 115));
}

TEST(DesktopWidgets, ReadsIdleAndTotalCpuTime)
{
    const auto [idle, total] = parseCpuTimes("cpu  100 0 50 800 50 0 0 0 0 0\ncpu0 1 2 3 4\n");
    EXPECT_EQ(idle, 850u);
    EXPECT_EQ(total, 1000u);
    EXPECT_EQ(parseCpuTimes("intr 5").second, 0u);
}

} // namespace cutefish::shell
