// SPDX-License-Identifier: BSD-3-Clause
// nexiloop: Finder-style colour tags for Files. A file's tags are the freedesktop
// "user.xdg.tags" extended attribute (comma separated, as Dolphin/Baloo write it),
// so they travel with the file on any filesystem that keeps user xattrs.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "base/signal.h"

namespace fm::tags {

struct TagColor
{
    const char* name;
    uint8_t r, g, b;
};

// The seven Finder colours, in Finder's order.
const std::vector<TagColor>& colors();
// The colour of a tag name (case-insensitive); grey for a tag that is not a colour.
TagColor colorOf(const std::string& tag);

// "tags:Red" <-> "Red".
inline constexpr char kScheme[] = "tags:";
bool isTagUrl(const std::string& url);
std::string tagOfUrl(const std::string& url);
std::string urlOfTag(const std::string& tag);

// Parse/format the attribute value: trimmed, empty parts dropped, duplicates
// (case-insensitive) dropped, order kept.
std::vector<std::string> parse(const std::string& value);
std::string format(const std::vector<std::string>& tags);

std::vector<std::string> read(const std::string& path);
bool write(const std::string& path, const std::vector<std::string>& tags);
bool has(const std::vector<std::string>& tags, const std::string& tag);
// Adds the tag when missing, removes it when there; false when the file kept its tags.
bool toggle(const std::string& path, const std::string& tag);

// Named tags (P5): the tags with a name rather than a colour that the sidebar lists and the tag
// menus offer. They are the user's list in namedFile() (one per line, in order), or the default
// ones (Work, Important, Project, Design, Family, Trips, Finance) until that file exists. A tag
// given to a file through Files joins the list.
std::string namedFile();
bool isColor(const std::string& tag);
std::vector<std::string> named();
// Adds a named tag at the end of the list; false for a colour, an empty name, a name with a
// line break or comma, or one listed already (case-insensitive).
bool remember(const std::string& tag);
// Takes a named tag off the list (the files keep it); false when it was not listed.
bool forget(const std::string& tag);
// After the list changed in this process.
cutefish::base::Signal<>& namedChanged();

// Files under root carrying the tag: breadth-first, hidden folders skipped,
// at most maxDepth folders deep and maxFound results.
std::vector<std::string> find(const std::string& root, const std::string& tag, int maxDepth = 8,
                              size_t maxFound = 5000);

} // namespace fm::tags
