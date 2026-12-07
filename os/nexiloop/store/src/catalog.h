// nexiloop App Store: the catalog of apps from Flathub (AppStream XML) and Debian (DEP-11 YAML),
// built once into a compact cache (index + details file) and read back in milliseconds.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace store {

enum class Source : uint8_t { Flathub = 0, Debian = 1 };
const char* sourceName(Source source);

// The store's own categories, each a set of freedesktop main/additional categories.
enum Category : uint32_t {
    Create = 1u << 0,
    Work = 1u << 1,
    Play = 1u << 2,
    Social = 1u << 3,
    Learn = 1u << 4,
    Develop = 1u << 5,
    Media = 1u << 6,
    Internet = 1u << 7,
    Utilities = 1u << 8,
    System = 1u << 9,
};

struct CategoryInfo
{
    Category bit;
    const char* name;
    const char* glyph;
    uint32_t colour; // the tile's accent, 0xRRGGBB
};
const std::vector<CategoryInfo>& categories();
uint32_t categoryBits(const std::vector<std::string>& freedesktopCategories);

struct App
{
    Source source = Source::Flathub;
    std::string id;        // AppStream id (org.gnome.Calculator)
    std::string name;
    std::string summary;
    std::string developer;
    // A local file, "https://..." to fetch, or a theme icon name.
    std::string icon;
    // Flatpak: the ref (app/org.x.Y/x86_64/stable); Debian: the package.
    std::string ref;
    std::string desktopId; // launchable, with .desktop
    std::string search;    // lower-case name, id, keywords and summary
    uint32_t categories = 0;
    bool verified = false;
    uint64_t detailsOffset = 0;
    uint32_t detailsSize = 0;

    // "flathub/<id>" or "deb/<package>": unique across the catalog.
    std::string key() const;
    // Flatpak app id (org.x.Y) from the ref; the package for Debian.
    std::string packageName() const;
};

struct Screenshot
{
    std::string thumbnail; // ~624 px wide
    std::string full;
    std::string caption;
};

struct Details
{
    std::string description; // plain text, paragraphs separated by a blank line
    std::vector<Screenshot> screenshots;
    std::string license;
    std::string homepage;
    std::string version;
    std::vector<std::string> keywords;
};

// Where the metadata comes from.
struct SourceFiles
{
    struct Flathub
    {
        std::string xml;     // appstream.xml(.gz)
        std::string iconDir; // .../icons (holds 128x128/, 64x64/)
    };
    std::vector<Flathub> flathub;
    struct Debian
    {
        std::string yaml; // Components-<arch>.yml(.gz)
        std::string iconDir; // extracted icons-*.tar.gz, holds 128x128/, 64x64/ (may be empty)
    };
    std::vector<Debian> debian;

    // The standard places on this system: the user's and the system's flathub appstream,
    // apt's DEP-11 lists, and icon directories under `iconCache`.
    static SourceFiles discover(const std::string& iconCache);
    // Size and modification time of every file, so a changed source rebuilds the cache.
    std::string stamp() const;
};

// Parsers, each calling `emit` for every desktop application. Exposed for tests.
using Emit = std::function<void(App&, Details&)>;
bool parseAppstreamXml(const std::string& path, const std::string& iconDir, const Emit& emit);
bool parseDep11(const std::string& path, const std::string& iconDir, const Emit& emit);
// "<p>One</p><ul><li>a</li></ul>" -> "One\n\n• a"
std::string markupToText(std::string_view markup);

class Catalog
{
public:
    // Parses the sources and writes index and details into `cacheDir`; false on failure.
    static bool build(const SourceFiles& sources, const std::string& cacheDir);
    // Null when there is no cache (or it is unreadable).
    static std::unique_ptr<Catalog> load(const std::string& cacheDir);

    const std::string& stamp() const { return m_stamp; }
    const std::vector<App>& apps() const { return m_apps; }
    size_t size() const { return m_apps.size(); }
    const App* find(const std::string& key) const;
    // By Flatpak app id or Debian package, in that source.
    const App* find(Source source, const std::string& packageName) const;
    std::optional<Details> details(const App& app) const;

    // Ranked by how well the name, keywords and summary match; Flathub first on a tie.
    // `boost` adds to an app's score (popularity).
    std::vector<const App*> search(std::string_view query, size_t limit = 200,
                                   const std::function<int(const App&)>& boost = {}) const;
    std::vector<const App*> inCategory(uint32_t bit, const std::function<int(const App&)>& boost = {}) const;

private:
    std::string m_stamp;
    std::string m_detailsPath;
    std::vector<App> m_apps;
    std::unordered_map<std::string, size_t> m_byKey;
};

std::string lowered(std::string_view text);

} // namespace store
