// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_DOCK_DOWNLOADS_STACK_H_
#define CUTEFISH_SHELL_DOCK_DOWNLOADS_STACK_H_

#include <cstddef>
#include <string>
#include <vector>

// nexiloop: the dock's Downloads stack, beside the Trash. Its menu lists the
// newest files of the Downloads folder, newest first.
namespace cutefish::shell::downloads_stack {

struct Item
{
    std::string path;
    std::string name;
    long long modified = 0;   // seconds since the epoch
};

std::string directory();
// The newest `limit` entries of `dir` (hidden ones and partial downloads
// left out), newest first.
std::vector<Item> newest(const std::string &dir, size_t limit = 12);
bool isEmpty(const std::string &dir);
// Opens a file or folder in its default application.
void open(const std::string &path);

} // namespace cutefish::shell::downloads_stack

#endif // CUTEFISH_SHELL_DOCK_DOWNLOADS_STACK_H_
