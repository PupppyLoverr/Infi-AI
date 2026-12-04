// nexiloop: colour tags (user.xdg.tags) for Files.
#include "core/tags.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>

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

// nexiloop: named tags reach the sidebar and the Tags menu; a new one written to a file is remembered.
TEST(Tags, NamedTagsAreListedAndRemembered)
{
    const std::filesystem::path data = std::filesystem::temp_directory_path() / ("tags-data-" + std::to_string(::getpid()));
    ::setenv("XDG_DATA_HOME", data.c_str(), 1);
    std::vector<std::string> named = tags::namedTags();
    ASSERT_FALSE(named.empty());
    EXPECT_EQ(named.front(), "Work");
    EXPECT_FALSE(tags::isColorTag("Work"));
    EXPECT_TRUE(tags::isColorTag("gray"));

    tags::remember("Receipts");
    tags::remember("Red");      // a colour: not a named tag
    tags::remember("receipts"); // already known, case-insensitively
    named = tags::namedTags();
    EXPECT_EQ(named.back(), "Receipts");
    EXPECT_EQ(std::count(named.begin(), named.end(), "Receipts"), 1);
    EXPECT_FALSE(tags::has(named, "Red"));

    const std::filesystem::path file = data / "note.txt";
    std::ofstream(file) << "x";
    if (tags::write(file.string(), {"Taxes 2026", "Blue"}))
        EXPECT_TRUE(tags::has(tags::namedTags(), "Taxes 2026"));
    std::filesystem::remove_all(data);
    ::unsetenv("XDG_DATA_HOME");
}
