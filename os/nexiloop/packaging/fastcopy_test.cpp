#include "fastcopy.h"

#include <cassert>
#include <fstream>
#include <iostream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

int main()
{
    const std::string dir = "/tmp/nexiloop-fastcopy-" + std::to_string(getpid());
    const std::string src = dir + "/src.bin";
    const std::string dst = dir + "/dst.bin";
    if (mkdir(dir.c_str(), 0700) != 0)
        return 1;
    std::vector<char> bytes(3 * 1024 * 1024);
    for (size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = char(i * 17);
    {
        std::ofstream out(src, std::ios::binary);
        out.write(bytes.data(), std::streamsize(bytes.size()));
    }
    double last = 0;
    const std::string error = installer::copyImageFile(src, dst, [&last](double fraction) { last = fraction; });
    if (!error.empty()) {
        std::cerr << error << '\n';
        return 1;
    }
    std::ifstream in(dst, std::ios::binary);
    std::vector<char> got((std::istreambuf_iterator<char>(in)), {});
    if (got != bytes) {
        std::cerr << "mismatch " << got.size() << " vs " << bytes.size() << '\n';
        return 1;
    }
    if (last < 0.99) {
        std::cerr << "progress stopped at " << last << '\n';
        return 1;
    }
    std::cout << "fastcopy ok " << bytes.size() << " bytes\n";
    return 0;
}
