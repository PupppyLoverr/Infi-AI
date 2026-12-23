// nexiloop: the weather file the desktop widget reads.

#include "shell/desktopwidgets/desktop_widgets.h"

#include <filesystem>
#include <fstream>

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

TEST(DesktopWidgets, DraggingACardMovesItInTheOrder)
{
    const std::vector<std::string> ids {"calendar", "weather", "system"};
    EXPECT_EQ(moveDesktopWidget(ids, 0, 2), (std::vector<std::string>{"weather", "system", "calendar"}));
    EXPECT_EQ(moveDesktopWidget(ids, 2, 0), (std::vector<std::string>{"system", "calendar", "weather"}));
    EXPECT_EQ(moveDesktopWidget(ids, 1, 1), ids);
    EXPECT_EQ(moveDesktopWidget(ids, 0, 3), ids);
    const auto cards = layoutDesktopWidgets(ids, 1.0, 2000);
    EXPECT_EQ(desktopWidgetAt(cards, 10, cards[1].y() + 5), 1);
    EXPECT_EQ(desktopWidgetAt(cards, -500, cards[2].y() + 5), 2);
    EXPECT_EQ(desktopWidgetAt({}, 0, 0), -1);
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

TEST(DesktopWidgets, KeepsCalendarReadableWhenAWindowIsOpen)
{
    EXPECT_DOUBLE_EQ(desktopWidgetFade("calendar", false), 1.0);
    EXPECT_DOUBLE_EQ(desktopWidgetFade("calendar", true), 0.66);
    EXPECT_DOUBLE_EQ(desktopWidgetFade("weather", true), 0.35);
}

TEST(DesktopWidgets, StartsANewColumnToTheLeftWhenTheScreenIsFull)
{
    const auto cards = layoutDesktopWidgets({"calendar", "weather", "system", "notes"}, 1.0, 520);
    ASSERT_EQ(cards.size(), 4u);
    EXPECT_EQ(cards[0], base::Rect(0, 0, 300, 236));
    EXPECT_EQ(cards[1], base::Rect(0, 250, 300, 128));
    EXPECT_EQ(cards[2], base::Rect(-314, 0, 300, 166));
    EXPECT_EQ(cards[3], base::Rect(-314, 180, 300, 150));
    EXPECT_EQ(layoutDesktopWidgets({"battery"}, 1.2, 50).front(), base::Rect(0, 0, 360, 115));
}

TEST(DesktopWidgets, ReadsIdleAndTotalCpuTime)
{
    const auto [idle, total] = parseCpuTimes("cpu  100 0 50 800 50 0 0 0 0 0\ncpu0 1 2 3 4\n");
    EXPECT_EQ(idle, 850u);
    EXPECT_EQ(total, 1000u);
    EXPECT_EQ(parseCpuTimes("intr 5").second, 0u);
}

TEST(DesktopWidgets, ReadsHifiStatus)
{
    const auto hifi = parseHifiStatus(R"({"pid":4242,"tabs":5,"sleeping":4,"agents":1,"memory_mb":300,)"
                                      R"("title":"nexiloop","pending":[{"id":1},{"id":2}]})");
    ASSERT_TRUE(hifi);
    EXPECT_EQ(hifi->title, "nexiloop");
    EXPECT_EQ(hifi->pending, 2);
    EXPECT_EQ(hifi->agents, 1);
    EXPECT_EQ(hifiSummary(*hifi), "5 tabs · 4 asleep · 300 MB");
    EXPECT_EQ(hifiSummary({true, 1, 1, 0, 0, 0, 0, ""}), "1 tab");
    EXPECT_FALSE(parseHifiStatus(""));
    EXPECT_FALSE(parseHifiStatus(R"({"tabs":2})"));
}

TEST(DesktopWidgets, ListsOnlyPicturesSortedAndCapped)
{
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "nexiloop-desktop-photos-test";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / "album.png");
    for (const char *name : {"b.JPG", "a.png", "c.webp", "notes.txt"})
        std::ofstream(dir / name) << "x";
    EXPECT_EQ(desktopPhotos(dir.string()),
              (std::vector<std::string> {(dir / "a.png").string(), (dir / "b.JPG").string(), (dir / "c.webp").string()}));
    EXPECT_EQ(desktopPhotos(dir.string(), 2).size(), 2u);
    EXPECT_TRUE(desktopPhotos((dir / "missing").string()).empty());
    std::filesystem::remove_all(dir);
}

} // namespace cutefish::shell
