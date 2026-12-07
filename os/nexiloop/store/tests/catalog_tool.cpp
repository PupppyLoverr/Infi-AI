// Builds the catalog from given sources and prints timings and a few lookups (manual check).
#include "catalog.h"
#include <chrono>
#include <cstdio>
using namespace store;
int main(int argc, char** argv)
{
    auto t0 = std::chrono::steady_clock::now();
    SourceFiles s = SourceFiles::discover("/tmp/nxs-icons");
    std::printf("flathub sources %zu, debian %zu\n", s.flathub.size(), s.debian.size());
    Catalog::build(s, "/tmp/nxs-cache");
    auto t1 = std::chrono::steady_clock::now();
    auto c = Catalog::load("/tmp/nxs-cache");
    auto t2 = std::chrono::steady_clock::now();
    std::printf("build %lld ms, load %lld ms, %zu apps\n",
                (long long)std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count(),
                (long long)std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t1).count(), c ? c->size() : 0);
    if (!c) return 1;
    for (int i = 1; i < argc; ++i) {
        auto t3 = std::chrono::steady_clock::now();
        auto hits = c->search(argv[i], 5);
        auto t4 = std::chrono::steady_clock::now();
        std::printf("search '%s' %lld us:\n", argv[i], (long long)std::chrono::duration_cast<std::chrono::microseconds>(t4 - t3).count());
        for (auto* a : hits) {
            auto d = c->details(*a);
            std::printf("  [%s] %s | %s | %s | dev=%s | icon=%s | ref=%s | desk=%s | ver=%d | cats=%x | shots=%zu | v=%s lic=%s\n    %.160s\n",
                        sourceName(a->source), a->key().c_str(), a->name.c_str(), a->summary.c_str(), a->developer.c_str(), a->icon.c_str(),
                        a->ref.c_str(), a->desktopId.c_str(), a->verified, a->categories, d ? d->screenshots.size() : 0,
                        d ? d->version.c_str() : "", d ? d->license.c_str() : "", d ? d->description.c_str() : "");
            if (d && !d->screenshots.empty()) std::printf("    shot0=%s\n", d->screenshots[0].thumbnail.c_str());
        }
    }
    size_t per[2] = {0, 0}, nocat = 0;
    for (auto& a : c->apps()) { per[int(a.source)]++; if (!a.categories) nocat++; }
    std::printf("flathub %zu debian %zu uncategorised %zu\n", per[0], per[1], nocat);
}
