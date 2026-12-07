// Copyright 2026 nexiloopOS
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_INPUT_KINETIC_SCROLL_CLIENTS_H_
#define CUTEFISH_INPUT_KINETIC_SCROLL_CLIENTS_H_

#include <string>
#include <vector>

namespace cutefish::input {

// Whether the process under `procDirectory` (/proc/<pid>) glides on after a two-finger scroll by
// itself: GTK, Chromium and Electron, and Firefox do, so the compositor leaves them alone rather
// than add a second glide. Looks at the executable's neighbours and the loaded libraries. An
// unreadable process is treated as gliding itself, which is the safe side.
bool clientScrollsKinetically(const std::string &procDirectory);

// The same decision from the facts, for tests.
struct ClientFacts {
    std::string executable;
    // Names of the files next to the executable.
    std::vector<std::string> siblings;
    // Paths of the mapped libraries.
    std::vector<std::string> libraries;
};
bool clientScrollsKinetically(const ClientFacts &facts);

} // namespace cutefish::input

#endif // CUTEFISH_INPUT_KINETIC_SCROLL_CLIENTS_H_
