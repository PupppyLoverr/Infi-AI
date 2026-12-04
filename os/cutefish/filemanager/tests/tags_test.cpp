// nexiloop: colour tags (user.xdg.tags) for Files.
#include "core/tags.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <unistd.h>

using namespace fm;

TEST(Tags, ParseAndFormat)
{
    EXPECT_EQ(tags::parse(" Red, blue ,,red,Work"), (std::vector<std::string> {"Red", "blue", "Work"}));
    EXPECT_EQ(tags::format({"Red", "Blue"}), "Red,Blue");
    EXPECT_TRUE(tags::parse("").empty());
}

TEST(Tags, Urls)
{
    EXPECT_TRUE(tags::isTagUrl("tags:Red"));
    EXPECT_EQ(tags::tagOfUrl("tags:///Green"), "Green");
    EXPECT_EQ(tags::urlOfTag("Blue"), "tags:Blue");
    EXPECT_FALSE(tags::isTagUrl("file:///tmp"));
    EXPECT_EQ(tags::colorOf("orange").r, 0xff);
    EXPECT_EQ(tags::colors().size(), 7u);
}

TEST(Tags, ToggleAndFind)
{
    const std::filesystem::path root = std::filesystem::temp_directory_path() / ("tags-test-" + std::to_string(::getpid()));
    std::filesystem::create_directories(root / "a" / "b");
    std::filesystem::create_directories(root / ".hidden");
    for (const auto& p : {root / "one.txt", root / "a" / "b" / "two.txt", root / ".hidden" / "three.txt"})
        std::ofstream(p) << "x";
    if (!tags::write((root / "one.txt").string(), {"Red"}))
        GTEST_SKIP() << "no user xattrs on " << root;
    EXPECT_EQ(tags::read((root / "one.txt").string()), (std::vector<std::string> {"Red"}));
    EXPECT_TRUE(tags::toggle((root / "a" / "b" / "two.txt").string(), "red"));
    EXPECT_TRUE(tags::toggle((root / ".hidden" / "three.txt").string(), "Red"));
    const auto found = tags::find(root.string(), "Red");
    ASSERT_EQ(found.size(), 2u);  // hidden folders are skipped
    EXPECT_TRUE(tags::toggle((root / "one.txt").string(), "RED"));
    EXPECT_TRUE(tags::read((root / "one.txt").string()).empty());
    EXPECT_EQ(tags::find(root.string(), "Red").size(), 1u);
    std::filesystem::remove_all(root);
}

// nexiloop (P5): the named tags the sidebar lists: the defaults until the user's list exists,
// then that list; a tag given to a file joins it; colours and bad names never do.
TEST(Tags, NamedTags)
{
    const std::filesystem::path data = std::filesystem::temp_directory_path() / ("tags-named-" + std::to_string(::getpid()));
    std::filesystem::create_directories(data);
    ::setenv("XDG_DATA_HOME", data.c_str(), 1);
    int changes = 0;
    auto subscription = tags::namedChanged().connect([&changes] { ++changes; });

    EXPECT_EQ(tags::named().size(), 7u);
    EXPECT_EQ(tags::named().front(), "Work");
    EXPECT_TRUE(tags::isColor("purple"));
    EXPECT_FALSE(tags::isColor("Work"));

    EXPECT_TRUE(tags::remember("Clients"));
    EXPECT_FALSE(tags::remember("clients"));   // listed already
    EXPECT_FALSE(tags::remember("Red"));       // a colour
    EXPECT_FALSE(tags::remember(""));
    EXPECT_FALSE(tags::remember("a,b"));
    EXPECT_FALSE(tags::remember(" Spaced "));
    EXPECT_EQ(changes, 1);
    EXPECT_EQ(tags::named().size(), 8u);
    EXPECT_EQ(tags::named().back(), "Clients");
    EXPECT_TRUE(std::filesystem::exists(tags::namedFile()));

    EXPECT_TRUE(tags::forget("WORK"));
    EXPECT_FALSE(tags::forget("Work"));
    EXPECT_EQ(changes, 2);
    EXPECT_EQ(tags::named().front(), "Important");

    // Every default taken away: the list stays empty rather than coming back.
    for (const std::string& tag : tags::named())
        tags::forget(tag);
    EXPECT_TRUE(tags::named().empty());

    // Tagging a file with a new name lists it.
    const std::string file = (data / "note.txt").string();
    std::ofstream(file) << "x";
    if (tags::write(file, {})) {
        EXPECT_TRUE(tags::toggle(file, "Receipts"));
        EXPECT_EQ(tags::named(), (std::vector<std::string> {"Receipts"}));
        EXPECT_TRUE(tags::toggle(file, "Blue"));
        EXPECT_EQ(tags::named().size(), 1u);  // colours are not named tags
    }
    ::unsetenv("XDG_DATA_HOME");
    std::filesystem::remove_all(data);
}
