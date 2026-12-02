// nexiloop: the Columns view's folders on the path, listing and fitting.

#include "views/columnsview.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>

using namespace fm::columns;

TEST(ColumnsTest, AncestorsInsideHomeStartAtHome)
{
    EXPECT_EQ(ancestors("/home/a/Documents/Work/2026", "/home/a"),
              (std::vector<std::string> {"/home/a", "/home/a/Documents", "/home/a/Documents/Work"}));
    EXPECT_EQ(ancestors("/home/a/Documents/", "/home/a/"), (std::vector<std::string> {"/home/a"}));
    EXPECT_TRUE(ancestors("/home/a", "/home/a").empty());
}

TEST(ColumnsTest, AncestorsOutsideHomeStartAtRoot)
{
    EXPECT_EQ(ancestors("/usr/share/icons", "/home/a"), (std::vector<std::string> {"/", "/usr", "/usr/share"}));
    EXPECT_EQ(ancestors("/etc", "/home/a"), (std::vector<std::string> {"/"}));
    EXPECT_TRUE(ancestors("/", "/home/a").empty());
    // A sibling whose name starts like home is not inside it.
    EXPECT_EQ(ancestors("/home/ab/x", "/home/a"), (std::vector<std::string> {"/", "/home", "/home/ab"}));
    EXPECT_TRUE(ancestors("trash:///", "/home/a").empty());
    EXPECT_EQ(ancestors("/home/a/x/../y", "/home/a"), (std::vector<std::string> {"/home/a"}));
}

TEST(ColumnsTest, ListSortsWithoutCaseAndHidesDotFiles)
{
    char tmpl[] = "/tmp/columns-XXXXXX";
    const std::string dir = mkdtemp(tmpl);
    std::filesystem::create_directory(dir + "/beta");
    std::ofstream(dir + "/Alpha.txt") << "x";
    std::ofstream(dir + "/.hidden") << "x";
    std::ofstream(dir + "/gamma") << "x";
    auto entries = list(dir, false);
    ASSERT_EQ(entries.size(), 3u);
    EXPECT_EQ(entries[0].name, "Alpha.txt");
    EXPECT_EQ(entries[1].name, "beta");
    EXPECT_TRUE(entries[1].isDir);
    EXPECT_FALSE(entries[0].isDir);
    EXPECT_EQ(entries[2].name, "gamma");
    EXPECT_EQ(list(dir, true).size(), 4u);
    EXPECT_TRUE(list(dir + "/missing", false).empty());
    std::filesystem::remove_all(dir);
}

TEST(ColumnsTest, FittingKeepsTheCurrentColumnAndPreview)
{
    EXPECT_EQ(fittingAncestors(1200, 5, true), 2);   // 1200-300-260 = 640 -> 2 columns of 220
    EXPECT_EQ(fittingAncestors(1200, 5, false), 4);  // 900 -> 4
    EXPECT_EQ(fittingAncestors(1200, 1, false), 1);
    EXPECT_EQ(fittingAncestors(500, 3, false), 0);   // 200 left: not one whole column
    EXPECT_EQ(fittingAncestors(250, 3, true), 0);
}
