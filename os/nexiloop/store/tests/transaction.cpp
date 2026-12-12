#include "flatpak.h"

#include <algorithm>
#include <iostream>

int main(int argc, char** argv)
{
    using namespace store::flatpak;
    if (argc != 3)
        return 2;
    const std::string action = argv[1], ref = argv[2];
    const auto match = [&](const Installed& item) { return !item.system && item.ref == ref; };
    const auto installed = [&] { return std::ranges::any_of(listInstalled(), match); };
    const auto op = action == "install" ? Op::Install : action == "update" ? Op::Update : Op::Remove;
    if (installed() != (op != Op::Install))
        return 1;
    if (op == Op::Update && !std::ranges::any_of(listUpdates(), match))
        return 1;
    int percent = 0;
    std::string error;
    if (!run(op, {ref}, false, "local-test",
             [&](int p, const std::string&) { percent = p; }, nullptr, &error)) {
        std::cerr << action << ": " << error << '\n';
        return 1;
    }
    return percent != 100 || installed() != (op != Op::Remove);
}
