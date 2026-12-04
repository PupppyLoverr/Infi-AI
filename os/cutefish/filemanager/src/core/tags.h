// SPDX-License-Identifier: BSD-3-Clause
// nexiloop: Finder-style colour tags for Files. A file's tags are the freedesktop
// "user.xdg.tags" extended attribute (comma separated, as Dolphin/Baloo write it),
// so they travel with the file on any filesystem that keeps user xattrs.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace fm::tags {

struct TagColor
{
    const char* name;
    uint8_t r, g, b;
};

// The seven Finder colours, in Finder's order.
const std::vector<TagColor>& colors();
// The named tags Files offers by default (Work, Important, ...), each with a colour.
const std::vector<TagColor>& namedColors();
// Every named (non-colour) tag for the sidebar and the Tags menu: the defaults, then the ones
// the user has written (remembered in $XDG_DATA_HOME/nexiloop/tags.list), in first-use order.
std::vector<std::string> namedTags();
bool isColorTag(const std::string& tag);
// Adds a non-colour tag to tags.list when it is new; write() calls it.
void remember(const std::string& tag);
std::string knownTagsFile();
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

// Files under root carrying the tag: breadth-first, hidden folders skipped,
// at most maxDepth folders deep and maxFound results.
std::vector<std::string> find(const std::string& root, const std::string& tag, int maxDepth = 8,
                              size_t maxFound = 5000);

} // namespace fm::tags
