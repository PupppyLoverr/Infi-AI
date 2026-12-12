#include "catalog.h"
#include "worker_command.h"

#include <expat.h>
#include <zlib.h>

#include <sys/stat.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <glob.h>

namespace fs = std::filesystem;

namespace store {

static constexpr const char* kCacheVersion = "nexiloop-store-catalog 3";

const char* sourceName(Source source)
{
    return source == Source::Flathub ? "Flathub" : "Debian";
}

const std::vector<CategoryInfo>& categories()
{
    static const std::vector<CategoryInfo> list = {
        {Create, "Create", "k22-pen-new-square", 0xFF7A45},
        {Work, "Work", "k22-tuning", 0x3385FF},
        {Play, "Play", "k22-bolt", 0x8266FF},
        {Social, "Socialize", "k22-chat-round-line", 0x35BF56},
        {Learn, "Learn", "k22-compass", 0xFEA042},
        {Develop, "Develop", "k22-code", 0x4F596B},
        {Media, "Music & Video", "k22-music-note", 0xFF5C6D},
        {Internet, "Internet", "k22-global", 0x1FA2C9},
        {Utilities, "Utilities", "k22-widget", 0x7C8796},
        {System, "System", "k22-monitor", 0x5E6B7D},
    };
    return list;
}

uint32_t categoryBits(const std::vector<std::string>& cats)
{
    uint32_t bits = 0;
    for (const std::string& c : cats) {
        if (c == "Graphics" || c == "2DGraphics" || c == "3DGraphics" || c == "VectorGraphics" || c == "RasterGraphics"
            || c == "Photography" || c == "AudioVideoEditing" || c == "Publishing" || c == "ArtificialIntelligence")
            bits |= Create;
        else if (c == "Office" || c == "WordProcessor" || c == "Spreadsheet" || c == "Presentation" || c == "Finance"
                 || c == "ProjectManagement" || c == "Calendar" || c == "ContactManagement")
            bits |= Work;
        else if (c == "Game" || c.ends_with("Game") || c == "Emulator")
            bits |= Play;
        else if (c == "InstantMessaging" || c == "Chat" || c == "Email" || c == "VideoConference" || c == "IRCClient"
                 || c == "Telephony" || c == "News" || c == "Feed")
            bits |= Social;
        else if (c == "Education" || c == "Science" || c == "Math" || c == "Astronomy" || c == "Languages"
                 || c == "Geography" || c == "Literature" || c == "Dictionary")
            bits |= Learn;
        else if (c == "Development" || c == "IDE" || c == "TextEditor" || c == "Debugger" || c == "RevisionControl"
                 || c == "WebDevelopment" || c == "Building")
            bits |= Develop;
        else if (c == "AudioVideo" || c == "Audio" || c == "Video" || c == "Music" || c == "Player" || c == "Recorder"
                 || c == "TV" || c == "Midi" || c == "Mixer")
            bits |= Media;
        else if (c == "Network" || c == "WebBrowser" || c == "FileTransfer" || c == "P2P" || c == "RemoteAccess")
            bits |= Internet;
        else if (c == "Utility" || c == "Accessibility" || c == "Archiving" || c == "Calculator" || c == "Clock"
                 || c == "Compression" || c == "FileTools" || c == "TextTools")
            bits |= Utilities;
        else if (c == "System" || c == "Settings" || c == "Monitor" || c == "Security" || c == "PackageManager"
                 || c == "TerminalEmulator" || c == "HardwareSettings" || c == "FileManager")
            bits |= System;
    }
    return bits;
}

std::string lowered(std::string_view text)
{
    std::string out(text);
    for (char& c : out)
        if (c >= 'A' && c <= 'Z')
            c = char(c - 'A' + 'a');
    return out;
}

std::string App::key() const
{
    return (source == Source::Flathub ? "flathub/" : "deb/") + packageName();
}

std::string App::packageName() const
{
    if (source == Source::Debian)
        return ref;
    // app/<id>/<arch>/<branch>
    const size_t a = ref.find('/');
    const size_t b = a == std::string::npos ? a : ref.find('/', a + 1);
    if (a == std::string::npos || b == std::string::npos)
        return id;
    return ref.substr(a + 1, b - a - 1);
}

// ---------------------------------------------------------------------------------------------
// Text helpers

static std::string collapseSpaces(std::string_view text)
{
    std::string out;
    bool space = false;
    for (char c : text) {
        if (c == ' ' || c == '\n' || c == '\t' || c == '\r') {
            space = !out.empty();
            continue;
        }
        if (space)
            out += ' ';
        space = false;
        out += c;
    }
    return out;
}

static std::string decodeEntities(std::string_view s)
{
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '&') {
            out += s[i];
            continue;
        }
        const size_t end = s.find(';', i);
        if (end == std::string::npos || end - i > 8) {
            out += s[i];
            continue;
        }
        const std::string_view e = s.substr(i + 1, end - i - 1);
        if (e == "amp") out += '&';
        else if (e == "lt") out += '<';
        else if (e == "gt") out += '>';
        else if (e == "quot") out += '"';
        else if (e == "apos") out += '\'';
        else if (e == "nbsp") out += ' ';
        else { out += s.substr(i, end - i + 1); }
        i = end;
    }
    return out;
}

std::string markupToText(std::string_view m)
{
    std::string out;
    std::string para;
    auto flush = [&](const char* prefix, bool tight) {
        std::string t = collapseSpaces(decodeEntities(para));
        para.clear();
        if (t.empty())
            return;
        if (!out.empty())
            out += tight ? "\n" : "\n\n";
        out += prefix;
        out += t;
    };
    bool inItem = false;
    bool lastWasItem = false;
    for (size_t i = 0; i < m.size();) {
        if (m[i] == '<') {
            const size_t end = m.find('>', i);
            if (end == std::string::npos)
                break;
            std::string tag = lowered(m.substr(i + 1, end - i - 1));
            const size_t sp = tag.find(' ');
            if (sp != std::string::npos)
                tag.resize(sp);
            if (tag == "p" || tag == "/p" || tag == "ul" || tag == "/ul" || tag == "ol" || tag == "/ol") {
                if (inItem) {
                    flush("• ", lastWasItem);
                    lastWasItem = true;
                } else {
                    flush("", false);
                    lastWasItem = false;
                }
                inItem = false;
            } else if (tag == "li") {
                if (inItem)
                    flush("• ", lastWasItem), lastWasItem = true;
                else
                    flush("", false), lastWasItem = false;
                inItem = true;
            } else if (tag == "/li") {
                flush("• ", lastWasItem);
                lastWasItem = true;
                inItem = false;
            } else if (tag == "br" || tag == "br/") {
                para += ' ';
            }
            i = end + 1;
            continue;
        }
        para += m[i++];
    }
    flush(inItem ? "• " : "", inItem && lastWasItem);
    return out;
}

static bool exists(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0;
}

// ---------------------------------------------------------------------------------------------
// gz reading (zlib reads plain files transparently)

class GzFile
{
public:
    explicit GzFile(const std::string& path) : m_file(gzopen(path.c_str(), "rb"))
    {
        if (m_file)
            gzbuffer(m_file, 256 * 1024);
    }
    ~GzFile()
    {
        if (m_file)
            gzclose(m_file);
    }
    explicit operator bool() const { return m_file != nullptr; }
    int read(char* buffer, unsigned size) { return gzread(m_file, buffer, size); }
    // One line without its newline; false at the end.
    bool line(std::string& out)
    {
        out.clear();
        char buffer[8192];
        while (gzgets(m_file, buffer, sizeof buffer)) {
            size_t n = std::strlen(buffer);
            if (n && buffer[n - 1] == '\n') {
                out.append(buffer, n - 1);
                return true;
            }
            out.append(buffer, n);
        }
        return !out.empty();
    }

private:
    gzFile m_file;
};

// ---------------------------------------------------------------------------------------------
// Flathub AppStream XML

namespace {

struct XmlState
{
    const std::string* iconDir;
    const Emit* emit;
    int depth = 0;
    // The component being read.
    bool inComponent = false;
    bool wanted = false;
    App app;
    Details details;
    std::vector<std::string> cats;
    std::string text;      // character data of the current leaf
    bool capture = false;
    std::string element;   // the depth-3 element being read
    bool skipLang = false; // that element is a translation
    // description
    bool inDescription = false;
    std::string markup;
    // icons
    std::string icon128, icon64, iconRemote, iconStock;
    std::string iconType;
    int iconHeight = 0;
    int iconScale = 1;
    // screenshots
    bool inScreenshot = false;
    Screenshot shot;
    int shotThumbWidth = 0;
    std::string imageType;
    int imageWidth = 0;
    bool defaultShot = false;
    // custom
    std::string customKey;
    std::string urlType;
    bool inReleases = false;
    bool gotVersion = false;
    bool inDeveloper = false;
    std::string developerName;
    bool inKeywords = false;
};

const char* attr(const char** atts, const char* name)
{
    for (int i = 0; atts[i]; i += 2)
        if (std::strcmp(atts[i], name) == 0)
            return atts[i + 1];
    return nullptr;
}

void finishIcon(XmlState& s)
{
    const std::string& dir = *s.iconDir;
    std::string icon;
    if (!s.icon128.empty() && !dir.empty()) {
        for (const char* sub : {"/128x128/", "/64x64/"}) {
            const std::string path = dir + sub + s.icon128;
            if (exists(path)) {
                icon = path;
                break;
            }
        }
    }
    if (icon.empty() && !s.icon64.empty() && !dir.empty() && exists(dir + "/64x64/" + s.icon64))
        icon = dir + "/64x64/" + s.icon64;
    if (icon.empty())
        icon = !s.iconRemote.empty() ? s.iconRemote : s.iconStock;
    s.app.icon = icon;
}

void XMLCALL startElement(void* data, const char* name, const char** atts)
{
    auto& s = *static_cast<XmlState*>(data);
    ++s.depth;
    if (s.depth == 2 && std::strcmp(name, "component") == 0) {
        s.inComponent = true;
        const char* type = attr(atts, "type");
        s.wanted = type && (std::strcmp(type, "desktop-application") == 0 || std::strcmp(type, "desktop") == 0);
        s.app = App();
        s.app.source = Source::Flathub;
        s.details = Details();
        s.cats.clear();
        s.icon128.clear(), s.icon64.clear(), s.iconRemote.clear(), s.iconStock.clear();
        s.gotVersion = false;
        s.developerName.clear();
        return;
    }
    if (!s.inComponent || !s.wanted)
        return;
    const bool lang = attr(atts, "xml:lang") != nullptr;
    if (s.inDescription) {
        if (!s.skipLang) {
            s.markup += '<';
            s.markup += name;
            s.markup += '>';
        }
        return;
    }
    if (s.depth == 3) {
        s.element = name;
        s.skipLang = lang;
        s.text.clear();
        s.capture = false;
        if (s.element == "description") {
            s.inDescription = true;
            s.markup.clear();
        } else if (s.element == "id" || s.element == "name" || s.element == "summary" || s.element == "developer_name"
                   || s.element == "project_license" || s.element == "bundle" || s.element == "launchable") {
            s.capture = !lang;
            if (s.element == "bundle") {
                const char* type = attr(atts, "type");
                s.capture = type && std::strcmp(type, "flatpak") == 0;
            }
            if (s.element == "launchable") {
                const char* type = attr(atts, "type");
                s.capture = type && std::strcmp(type, "desktop-id") == 0;
            }
        } else if (s.element == "icon") {
            const char* type = attr(atts, "type");
            const char* height = attr(atts, "height");
            const char* scale = attr(atts, "scale");
            s.iconType = type ? type : "";
            s.iconHeight = height ? std::atoi(height) : 0;
            s.iconScale = scale ? std::atoi(scale) : 1;
            s.capture = true;
        } else if (s.element == "url") {
            const char* type = attr(atts, "type");
            s.urlType = type ? type : "";
            s.capture = s.urlType == "homepage";
        } else if (s.element == "releases") {
            s.inReleases = true;
        } else if (s.element == "developer") {
            s.inDeveloper = true;
        } else if (s.element == "keywords") {
            s.inKeywords = !lang;
        }
        return;
    }
    if (s.depth == 4) {
        if (s.element == "categories" && std::strcmp(name, "category") == 0) {
            s.text.clear();
            s.capture = true;
        } else if (s.element == "keywords" && s.inKeywords && std::strcmp(name, "keyword") == 0) {
            s.text.clear();
            s.capture = !lang;
        } else if (s.element == "screenshots" && std::strcmp(name, "screenshot") == 0) {
            s.inScreenshot = true;
            s.shot = Screenshot();
            s.shotThumbWidth = 0;
            const char* type = attr(atts, "type");
            s.defaultShot = type && std::strcmp(type, "default") == 0;
        } else if (s.element == "releases" && std::strcmp(name, "release") == 0 && !s.gotVersion) {
            if (const char* v = attr(atts, "version")) {
                s.details.version = v;
                s.gotVersion = true;
            }
        } else if (s.element == "developer" && std::strcmp(name, "name") == 0) {
            s.text.clear();
            s.capture = !lang;
        } else if (s.element == "custom" && std::strcmp(name, "value") == 0) {
            const char* key = attr(atts, "key");
            s.customKey = key ? key : "";
            s.text.clear();
            s.capture = s.customKey == "flathub::verification::verified";
        }
        return;
    }
    if (s.depth == 5 && s.inScreenshot) {
        if (std::strcmp(name, "image") == 0) {
            const char* type = attr(atts, "type");
            const char* width = attr(atts, "width");
            s.imageType = type ? type : "";
            s.imageWidth = width ? std::atoi(width) : 0;
            s.text.clear();
            s.capture = !lang;
        } else if (std::strcmp(name, "caption") == 0) {
            s.text.clear();
            s.capture = !lang;
            s.imageType = "caption";
        }
    }
}

void XMLCALL endElement(void* data, const char* name)
{
    auto& s = *static_cast<XmlState*>(data);
    const int depth = s.depth--;
    if (!s.inComponent)
        return;
    if (depth == 2) {
        s.inComponent = false;
        if (!s.wanted || s.app.id.empty() || s.app.name.empty() || s.app.ref.empty() || !s.app.ref.starts_with("app/"))
            return;
        if (s.app.developer.empty())
            s.app.developer = s.developerName;
        s.app.categories = categoryBits(s.cats);
        finishIcon(s);
        (*s.emit)(s.app, s.details);
        return;
    }
    if (!s.wanted)
        return;
    if (s.inDescription) {
        if (depth == 3) {
            s.inDescription = false;
            if (!s.skipLang && s.details.description.empty())
                s.details.description = markupToText(s.markup);
        } else if (!s.skipLang) {
            s.markup += "</";
            s.markup += name;
            s.markup += '>';
        }
        return;
    }
    if (depth == 3) {
        const std::string t = collapseSpaces(s.text);
        if (s.capture) {
            if (s.element == "id") s.app.id = t;
            else if (s.element == "name" && s.app.name.empty()) s.app.name = t;
            else if (s.element == "summary" && s.app.summary.empty()) s.app.summary = t;
            else if (s.element == "developer_name" && s.developerName.empty()) s.developerName = t;
            else if (s.element == "project_license") s.details.license = t;
            else if (s.element == "bundle") s.app.ref = t;
            else if (s.element == "launchable" && s.app.desktopId.empty()) s.app.desktopId = t;
            else if (s.element == "url") s.details.homepage = t;
            else if (s.element == "icon") {
                if (s.iconType == "cached" && s.iconScale == 1) {
                    if (s.iconHeight >= 128) s.icon128 = t;
                    else if (s.iconHeight >= 64) s.icon64 = t;
                } else if (s.iconType == "remote" && s.iconScale == 1 && s.iconRemote.empty()) {
                    s.iconRemote = t;
                } else if (s.iconType == "stock") {
                    s.iconStock = t;
                }
            }
        }
        s.capture = false;
        if (s.element == "releases") s.inReleases = false;
        if (s.element == "developer") s.inDeveloper = false;
        if (s.element == "keywords") s.inKeywords = false;
        s.element.clear();
        return;
    }
    if (depth == 4) {
        const std::string t = collapseSpaces(s.text);
        if (s.capture) {
            if (s.element == "categories") s.cats.push_back(t);
            else if (s.element == "keywords") s.details.keywords.push_back(t);
            else if (s.element == "developer" && s.app.developer.empty()) s.app.developer = t;
            else if (s.element == "custom" && t == "true") s.app.verified = true;
        }
        if (s.element == "screenshots" && s.inScreenshot) {
            s.inScreenshot = false;
            // A thumbnail too small for the detail page: the source image instead.
            if (s.shotThumbWidth < 400 && !s.shot.full.empty())
                s.shot.thumbnail = s.shot.full;
            if (s.shot.thumbnail.empty())
                s.shot.thumbnail = s.shot.full;
            if (!s.shot.thumbnail.empty()) {
                if (s.defaultShot)
                    s.details.screenshots.insert(s.details.screenshots.begin(), s.shot);
                else
                    s.details.screenshots.push_back(s.shot);
            }
        }
        s.capture = false;
        return;
    }
    if (depth == 5 && s.inScreenshot) {
        const std::string t = collapseSpaces(s.text);
        if (s.capture) {
            if (s.imageType == "caption") {
                s.shot.caption = t;
            } else if (s.imageType == "source") {
                s.shot.full = t;
            } else if (s.imageType == "thumbnail") {
                // The one nearest 624 px wide.
                if (s.shotThumbWidth == 0 || std::abs(s.imageWidth - 624) < std::abs(s.shotThumbWidth - 624)) {
                    s.shot.thumbnail = t;
                    s.shotThumbWidth = s.imageWidth;
                }
            }
        }
        s.capture = false;
    }
}

void XMLCALL characters(void* data, const char* text, int length)
{
    auto& s = *static_cast<XmlState*>(data);
    if (s.inDescription && !s.skipLang) {
        // Escape again: markupToText decodes.
        for (int i = 0; i < length; ++i) {
            const char c = text[i];
            if (c == '<') s.markup += "&lt;";
            else if (c == '>') s.markup += "&gt;";
            else if (c == '&') s.markup += "&amp;";
            else s.markup += c;
        }
        return;
    }
    if (s.capture)
        s.text.append(text, size_t(length));
}

} // namespace

bool parseAppstreamXml(const std::string& path, const std::string& iconDir, const Emit& emit)
{
    GzFile file(path);
    if (!file)
        return false;
    XML_Parser parser = XML_ParserCreate("UTF-8");
    XmlState state;
    state.iconDir = &iconDir;
    state.emit = &emit;
    XML_SetUserData(parser, &state);
    XML_SetElementHandler(parser, startElement, endElement);
    XML_SetCharacterDataHandler(parser, characters);
    std::vector<char> buffer(256 * 1024);
    bool ok = true;
    for (;;) {
        const int n = file.read(buffer.data(), unsigned(buffer.size()));
        if (n < 0) {
            ok = false;
            break;
        }
        if (XML_Parse(parser, buffer.data(), n, n == 0) == XML_STATUS_ERROR) {
            std::fprintf(stderr, "nexiloop-store: %s: %s\n", path.c_str(), XML_ErrorString(XML_GetErrorCode(parser)));
            ok = false;
            break;
        }
        if (n == 0)
            break;
    }
    XML_ParserFree(parser);
    return ok;
}

// ---------------------------------------------------------------------------------------------
// Debian DEP-11 YAML: a document per component; only the fields the store shows are read.

namespace {

int indentOf(const std::string& line)
{
    int n = 0;
    while (n < int(line.size()) && line[size_t(n)] == ' ')
        ++n;
    return n;
}

std::string unquote(std::string v)
{
    while (!v.empty() && (v.back() == ' ' || v.back() == '\r'))
        v.pop_back();
    if (v.size() >= 2 && v.front() == '\'' && v.back() == '\'') {
        v = v.substr(1, v.size() - 2);
        std::string out;
        for (size_t i = 0; i < v.size(); ++i) {
            out += v[i];
            if (v[i] == '\'' && i + 1 < v.size() && v[i + 1] == '\'')
                ++i;
        }
        return out;
    }
    if (v.size() >= 2 && v.front() == '"' && v.back() == '"') {
        v = v.substr(1, v.size() - 2);
        std::string out;
        for (size_t i = 0; i < v.size(); ++i) {
            if (v[i] == '\\' && i + 1 < v.size()) {
                const char n = v[++i];
                if (n == 'n') out += '\n';
                else if (n == 't') out += ' ';
                else if (n == 'U' || n == 'u' || n == 'x') {
                    const size_t len = n == 'U' ? 8 : n == 'u' ? 4 : 2;
                    const uint32_t cp = uint32_t(std::strtoul(v.substr(i + 1, len).c_str(), nullptr, 16));
                    i += len;
                    if (cp < 0x80) out += char(cp);
                    else if (cp < 0x800) out += char(0xC0 | (cp >> 6)), out += char(0x80 | (cp & 0x3F));
                    else if (cp < 0x10000) out += char(0xE0 | (cp >> 12)), out += char(0x80 | ((cp >> 6) & 0x3F)), out += char(0x80 | (cp & 0x3F));
                    else out += char(0xF0 | (cp >> 18)), out += char(0x80 | ((cp >> 12) & 0x3F)), out += char(0x80 | ((cp >> 6) & 0x3F)), out += char(0x80 | (cp & 0x3F));
                } else out += n;
            } else {
                out += v[i];
            }
        }
        return out;
    }
    return v;
}

// The value of "key: value" (after the colon) when the line, stripped of `indent` spaces and an
// optional "- ", starts with key.
bool keyValue(const std::string& line, std::string_view key, std::string& value)
{
    size_t i = 0;
    while (i < line.size() && line[i] == ' ')
        ++i;
    if (line.compare(i, 2, "- ") == 0)
        i += 2;
    if (line.compare(i, key.size(), key) != 0 || line.size() <= i + key.size() || line[i + key.size()] != ':')
        return false;
    i += key.size() + 1;
    while (i < line.size() && line[i] == ' ')
        ++i;
    value = line.substr(i);
    return true;
}

// A scalar starting on lines[at] (its value part `first`), continued by lines indented more than
// `indent`: plain/quoted multi-line scalars fold with spaces; ">-" and "|" blocks as YAML does.
std::string scalar(const std::vector<std::string>& lines, size_t& at, const std::string& first, int indent)
{
    std::string v = first;
    if (v == ">-" || v == ">" || v == "|" || v == "|-") {
        const bool literal = v[0] == '|';
        std::string out;
        bool blank = false;
        while (at + 1 < lines.size()) {
            const std::string& next = lines[at + 1];
            const bool empty = next.find_first_not_of(' ') == std::string::npos;
            if (!empty && indentOf(next) <= indent)
                break;
            ++at;
            if (empty) {
                blank = true;
                continue;
            }
            const std::string t = next.substr(size_t(indentOf(next)));
            if (!out.empty())
                out += (blank || literal) ? "\n" : " ";
            out += t;
            blank = false;
        }
        return out;
    }
    while (at + 1 < lines.size()) {
        const std::string& next = lines[at + 1];
        if (next.find_first_not_of(' ') == std::string::npos || indentOf(next) <= indent)
            break;
        ++at;
        v += ' ';
        v += next.substr(size_t(indentOf(next)));
    }
    return unquote(v);
}

struct Doc
{
    std::vector<std::string> lines;
};

// The C (untranslated) value inside a translated block starting after lines[start].
std::string untranslated(const std::vector<std::string>& lines, size_t start, size_t end, int indent)
{
    for (size_t i = start + 1; i < end; ++i) {
        const int ind = indentOf(lines[i]);
        if (ind <= indent && lines[i].find_first_not_of(' ') != std::string::npos)
            break;
        std::string v;
        if (ind == indent + 2 && keyValue(lines[i], "C", v))
            return scalar(lines, i, v, ind);
    }
    return {};
}

void parseDoc(const std::vector<std::string>& L, const std::string& origin, const std::string& mediaBase,
              const std::string& iconDir, const Emit& emit)
{
    App app;
    app.source = Source::Debian;
    Details details;
    std::string type;
    std::vector<std::string> cats;
    std::string icon128, icon64, remote128, remote64, stock;
    // Top-level blocks.
    for (size_t i = 0; i < L.size(); ++i) {
        const std::string& line = L[i];
        if (line.empty() || line[0] == ' ' || line[0] == '-')
            continue;
        const size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        const std::string key = line.substr(0, colon);
        std::string value = line.substr(colon + 1);
        if (!value.empty() && value[0] == ' ')
            value.erase(0, 1);
        size_t end = i + 1;
        while (end < L.size() && (L[end].empty() || L[end][0] == ' ' || L[end][0] == '-'))
            ++end;
        if (key == "Type") type = value;
        else if (key == "ID") app.id = unquote(value);
        else if (key == "Package") app.ref = unquote(value);
        else if (key == "ProjectLicense") details.license = unquote(value);
        else if (key == "Name") app.name = untranslated(L, i, end, 0);
        else if (key == "Summary") app.summary = untranslated(L, i, end, 0);
        else if (key == "DeveloperName") app.developer = untranslated(L, i, end, 0);
        else if (key == "Description") details.description = markupToText(untranslated(L, i, end, 0));
        else if (key == "Developer") {
            for (size_t j = i + 1; j < end; ++j) {
                std::string v;
                if (indentOf(L[j]) == 2 && keyValue(L[j], "name", v)) {
                    std::string name = untranslated(L, j, end, 2);
                    if (!name.empty())
                        app.developer = name;
                    break;
                }
            }
        } else if (key == "Categories") {
            for (size_t j = i + 1; j < end; ++j)
                if (L[j].starts_with("- "))
                    cats.push_back(unquote(L[j].substr(2)));
        } else if (key == "Keywords") {
            bool inC = false;
            for (size_t j = i + 1; j < end; ++j) {
                if (indentOf(L[j]) == 2 && L[j].compare(2, 2, "C:") == 0) {
                    inC = true;
                    continue;
                }
                if (indentOf(L[j]) == 2 && L[j][2] != '-')
                    inC = false;
                if (inC && L[j].compare(2, 2, "- ") == 0)
                    details.keywords.push_back(unquote(L[j].substr(4)));
            }
        } else if (key == "Url") {
            for (size_t j = i + 1; j < end; ++j) {
                std::string v;
                if (keyValue(L[j], "homepage", v))
                    details.homepage = unquote(v);
            }
        } else if (key == "Launchable") {
            for (size_t j = i + 1; j < end; ++j)
                if (app.desktopId.empty() && L[j].starts_with("  - "))
                    app.desktopId = unquote(L[j].substr(4));
        } else if (key == "Releases") {
            for (size_t j = i + 1; j < end && details.version.empty(); ++j) {
                std::string v;
                if (L[j].starts_with("- ") && keyValue(L[j], "version", v))
                    details.version = unquote(v);
            }
        } else if (key == "Icon") {
            std::string section;
            for (size_t j = i + 1; j < end; ++j) {
                std::string v;
                if (indentOf(L[j]) == 2 && L[j][2] != '-') {
                    const size_t c = L[j].find(':');
                    section = L[j].substr(2, c == std::string::npos ? std::string::npos : c - 2);
                    if (section == "stock" && c != std::string::npos)
                        stock = unquote(L[j].substr(c + 1 + (L[j].size() > c + 1 && L[j][c + 1] == ' ')));
                    continue;
                }
                std::string name;
                if (keyValue(L[j], section == "remote" ? "url" : "name", name)) {
                    int width = 0;
                    for (size_t k = j + 1; k < end && !L[k].starts_with("  - ") && indentOf(L[k]) > 2; ++k) {
                        std::string w;
                        if (keyValue(L[k], "width", w))
                            width = std::atoi(w.c_str());
                    }
                    name = unquote(name);
                    if (section == "cached") {
                        if (width >= 128) icon128 = name;
                        else if (width >= 64) icon64 = name;
                    } else if (section == "remote") {
                        if (width >= 128) remote128 = name;
                        else if (remote64.empty()) remote64 = name;
                    }
                }
            }
        } else if (key == "Screenshots") {
            Screenshot shot;
            int best = 0;
            bool inThumbs = false, inSource = false, isDefault = false;
            auto push = [&] {
                if (best < 400 && !shot.full.empty())
                    shot.thumbnail = shot.full;
                if (shot.thumbnail.empty())
                    shot.thumbnail = shot.full;
                if (!shot.thumbnail.empty()) {
                    if (isDefault) details.screenshots.insert(details.screenshots.begin(), shot);
                    else details.screenshots.push_back(shot);
                }
                shot = Screenshot();
                best = 0;
                isDefault = false;
            };
            for (size_t j = i + 1; j < end; ++j) {
                const std::string& l = L[j];
                if (l.starts_with("- ")) {
                    if (j > i + 1)
                        push();
                    inThumbs = inSource = false;
                }
                std::string v;
                if (keyValue(l, "default", v) && indentOf(l) == 0) isDefault = v == "true";
                if (indentOf(l) == 2 || (indentOf(l) == 0 && l.starts_with("- "))) {
                    const std::string body = l.substr(l.starts_with("- ") ? 2 : 2);
                    if (body.starts_with("thumbnails:")) inThumbs = true, inSource = false;
                    else if (body.starts_with("source-image:")) inSource = true, inThumbs = false;
                    else if (!body.starts_with("- ")) inThumbs = inSource = false;
                }
                if (keyValue(l, "url", v)) {
                    v = mediaBase + "/" + unquote(v);
                    if (inSource) {
                        shot.full = v;
                    } else if (inThumbs) {
                        int width = 0;
                        for (size_t k = j + 1; k < end && !L[k].starts_with("  - ") && indentOf(L[k]) > 2; ++k) {
                            std::string w;
                            if (keyValue(L[k], "width", w))
                                width = std::atoi(w.c_str());
                        }
                        if (best == 0 || std::abs(width - 624) < std::abs(best - 624)) {
                            shot.thumbnail = v;
                            best = width;
                        }
                    }
                }
            }
            push();
        }
        i = end - 1;
    }
    if ((type != "desktop-application" && type != "desktop") || app.id.empty() || app.name.empty() || app.ref.empty())
        return;
    app.categories = categoryBits(cats);
    // Icons: the extracted tarball, then appstream's own cache, then the media server.
    auto local = [&](const std::string& name) -> std::string {
        if (name.empty())
            return {};
        for (const std::string& base : {iconDir, "/var/lib/swcatalog/icons/" + origin, "/var/cache/swcatalog/icons/" + origin,
                                        "/usr/share/swcatalog/icons/" + origin}) {
            if (base.empty())
                continue;
            for (const char* sub : {"/128x128/", "/64x64/"})
                if (exists(base + sub + name))
                    return base + sub + name;
        }
        return {};
    };
    app.icon = local(icon128);
    if (app.icon.empty())
        app.icon = local(icon64);
    if (app.icon.empty() && !remote128.empty())
        app.icon = mediaBase + "/" + remote128;
    if (app.icon.empty() && !remote64.empty())
        app.icon = mediaBase + "/" + remote64;
    if (app.icon.empty())
        app.icon = stock;
    if (app.desktopId.empty() && app.id.ends_with(".desktop"))
        app.desktopId = app.id;
    emit(app, details);
}

} // namespace

bool parseDep11(const std::string& path, const std::string& iconDir, const Emit& emit)
{
    GzFile file(path);
    if (!file)
        return false;
    std::string origin, mediaBase;
    std::vector<std::string> doc;
    std::string line;
    bool header = true;
    auto flush = [&] {
        if (header) {
            for (const std::string& l : doc) {
                std::string v;
                if (keyValue(l, "Origin", v)) origin = unquote(v);
                if (keyValue(l, "MediaBaseUrl", v)) mediaBase = unquote(v);
            }
            header = false;
        } else if (!doc.empty()) {
            parseDoc(doc, origin, mediaBase, iconDir, emit);
        }
        doc.clear();
    };
    bool started = false;
    while (file.line(line)) {
        if (line == "---") {
            if (started)
                flush();
            started = true;
            continue;
        }
        doc.push_back(line);
    }
    flush();
    return true;
}

// ---------------------------------------------------------------------------------------------
// Sources

static std::string flatpakArch()
{
    struct utsname u;
    ::uname(&u);
    const std::string m = u.machine;
    if (m == "x86_64" || m == "amd64") return "x86_64";
    if (m == "aarch64" || m == "arm64") return "aarch64";
    return m;
}

static long long mtimeOf(const std::string& path, long long* size = nullptr)
{
    struct stat st;
    if (::stat(path.c_str(), &st) != 0)
        return -1;
    if (size)
        *size = st.st_size;
    return st.st_mtim.tv_sec;
}

SourceFiles SourceFiles::discover(const std::string& iconCache)
{
    SourceFiles s;
    const char* xdg = std::getenv("XDG_DATA_HOME");
    const char* home = std::getenv("HOME");
    const std::string user = xdg && *xdg ? std::string(xdg) + "/flatpak" : std::string(home ? home : "") + "/.local/share/flatpak";
    // The newest of the user's and the system's Flathub metadata (they describe the same remote).
    std::string bestXml, bestIcons;
    long long bestTime = -1;
    for (const std::string& base : {user, std::string("/var/lib/flatpak")}) {
        const std::string dir = base + "/appstream/flathub/" + flatpakArch() + "/active";
        for (const char* name : {"/appstream.xml.gz", "/appstream.xml"}) {
            const long long t = mtimeOf(dir + name);
            if (t > bestTime) {
                bestTime = t;
                bestXml = dir + name;
                bestIcons = dir + "/icons";
            }
        }
    }
    if (const char* extra = std::getenv("NEXILOOP_STORE_FLATHUB_XML")) {
        bestXml = extra;
        bestIcons = std::getenv("NEXILOOP_STORE_FLATHUB_ICONS") ? std::getenv("NEXILOOP_STORE_FLATHUB_ICONS") : "";
    }
    if (!bestXml.empty())
        s.flathub.push_back({bestXml, bestIcons});
    std::vector<std::string> yamls;
    if (const char* extra = std::getenv("NEXILOOP_STORE_DEP11")) {
        yamls.push_back(extra);
    } else {
        glob_t g {};
        if (::glob("/var/lib/apt/lists/*_dep11_Components-*.yml*", 0, nullptr, &g) == 0)
            for (size_t i = 0; i < g.gl_pathc; ++i)
                yamls.push_back(g.gl_pathv[i]);
        globfree(&g);
    }
    for (const std::string& y : yamls) {
        // ..._main_dep11_Components-amd64.yml.gz -> icons under iconCache/..._main_dep11
        std::string base = fs::path(y).filename().string();
        const size_t c = base.find("_Components-");
        base = c == std::string::npos ? base : base.substr(0, c);
        s.debian.push_back({y, iconCache.empty() ? std::string() : iconCache + "/" + base});
    }
    return s;
}

static std::string iconArchive(const SourceFiles::Debian& source, const char* size)
{
    const fs::path yaml(source.yaml);
    const std::string name = yaml.filename().string();
    const size_t c = name.find("_Components-");
    if (source.iconDir.empty() || c == std::string::npos)
        return {};
    return (yaml.parent_path() / (name.substr(0, c) + "_icons-" + size + ".tar.gz")).string();
}

std::string SourceFiles::stamp() const
{
    std::string out = kCacheVersion;
    auto add = [&](const std::string& path) {
        long long size = 0;
        const long long t = mtimeOf(path, &size);
        out += "|" + path + ":" + std::to_string(size) + ":" + std::to_string(t);
    };
    for (const auto& f : flathub)
        add(f.xml);
    for (const auto& d : debian) {
        add(d.yaml);
        for (const char* size : {"128x128", "64x64"}) {
            const auto archive = iconArchive(d, size);
            if (!archive.empty() && exists(archive))
                add(archive);
        }
    }
    return out;
}

// Debian's icon tarballs sit beside the YAML (icons-128x128.tar.gz, icons-64x64.tar.gz); they are
// unpacked once per change into the icon cache.
static void unpackDebianIcons(const SourceFiles::Debian& d)
{
    for (const char* size : {"128x128", "64x64"}) {
        const std::string tarball = iconArchive(d, size);
        if (tarball.empty() || !exists(tarball))
            continue;
        const std::string out = d.iconDir + "/" + size;
        const std::string stampFile = out + "/.stamp";
        long long bytes = 0;
        const auto modified = mtimeOf(tarball, &bytes);
        const std::string want = std::to_string(modified) + ":" + std::to_string(bytes);
        std::string have;
        {
            std::ifstream in(stampFile);
            std::getline(in, have);
        }
        if (have == want)
            continue;
        std::error_code ec;
        fs::create_directories(out, ec);
        if (workerCommand({"/usr/bin/tar", "-xzf", tarball, "-C", out}))
            std::ofstream(stampFile) << want << "\n";
    }
}

// ---------------------------------------------------------------------------------------------
// Cache files

namespace {

void put(std::string& out, uint32_t v)
{
    out.append(reinterpret_cast<const char*>(&v), sizeof v);
}
void put(std::string& out, const std::string& s)
{
    put(out, uint32_t(s.size()));
    out += s;
}

struct Reader
{
    const char* p;
    const char* end;
    bool ok = true;
    uint32_t u32()
    {
        if (end - p < 4) {
            ok = false;
            return 0;
        }
        uint32_t v;
        std::memcpy(&v, p, 4);
        p += 4;
        return v;
    }
    std::string str()
    {
        const uint32_t n = u32();
        if (!ok || uint32_t(end - p) < n) {
            ok = false;
            return {};
        }
        std::string s(p, n);
        p += n;
        return s;
    }
};

std::string serializeDetails(const Details& d)
{
    std::string out;
    put(out, d.description);
    put(out, d.license);
    put(out, d.homepage);
    put(out, d.version);
    put(out, uint32_t(d.screenshots.size()));
    for (const Screenshot& s : d.screenshots) {
        put(out, s.thumbnail);
        put(out, s.full);
        put(out, s.caption);
    }
    put(out, uint32_t(d.keywords.size()));
    for (const std::string& k : d.keywords)
        put(out, k);
    return out;
}

bool writeFile(const std::string& path, const std::string& data)
{
    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out)
            return false;
        out.write(data.data(), std::streamsize(data.size()));
        if (!out)
            return false;
    }
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}

bool readFile(const std::string& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    in.seekg(0, std::ios::end);
    out.resize(size_t(in.tellg()));
    in.seekg(0);
    in.read(out.data(), std::streamsize(out.size()));
    return bool(in);
}

std::string searchText(const App& app, const Details& d)
{
    std::string s = lowered(app.name) + "\n" + lowered(app.packageName()) + "\n";
    for (const std::string& k : d.keywords)
        s += lowered(k) + " ";
    s += "\n" + lowered(app.summary);
    return s;
}

} // namespace

bool Catalog::build(const SourceFiles& sources, const std::string& cacheDir)
{
    std::error_code ec;
    fs::create_directories(cacheDir, ec);
    std::string index, details;
    std::unordered_map<std::string, bool> seen;
    uint32_t count = 0;
    std::string records;
    const Emit emit = [&](App& app, Details& d) {
        const std::string key = app.key();
        if (seen.count(key))
            return;
        seen[key] = true;
        const std::string blob = serializeDetails(d);
        app.detailsOffset = details.size();
        app.detailsSize = uint32_t(blob.size());
        details += blob;
        put(records, uint32_t(app.source));
        put(records, app.id);
        put(records, app.name);
        put(records, app.summary);
        put(records, app.developer);
        put(records, app.icon);
        put(records, app.ref);
        put(records, app.desktopId);
        put(records, searchText(app, d));
        put(records, app.categories);
        put(records, uint32_t(app.verified));
        put(records, uint32_t(app.detailsOffset));
        put(records, app.detailsSize);
        ++count;
    };
    for (const auto& f : sources.flathub)
        parseAppstreamXml(f.xml, f.iconDir, emit);
    for (const auto& d : sources.debian) {
        unpackDebianIcons(d);
        parseDep11(d.yaml, d.iconDir, emit);
    }
    put(index, sources.stamp());
    put(index, count);
    index += records;
    return writeFile(cacheDir + "/details.bin", details) && writeFile(cacheDir + "/index.bin", index);
}

std::unique_ptr<Catalog> Catalog::load(const std::string& cacheDir)
{
    std::string data;
    if (!readFile(cacheDir + "/index.bin", data))
        return nullptr;
    auto catalog = std::make_unique<Catalog>();
    Reader r {data.data(), data.data() + data.size()};
    catalog->m_stamp = r.str();
    if (!catalog->m_stamp.starts_with(kCacheVersion))
        return nullptr;
    const uint32_t count = r.u32();
    catalog->m_apps.reserve(count);
    for (uint32_t i = 0; i < count && r.ok; ++i) {
        App app;
        app.source = Source(r.u32());
        app.id = r.str();
        app.name = r.str();
        app.summary = r.str();
        app.developer = r.str();
        app.icon = r.str();
        app.ref = r.str();
        app.desktopId = r.str();
        app.search = r.str();
        app.categories = r.u32();
        app.verified = r.u32() != 0;
        app.detailsOffset = r.u32();
        app.detailsSize = r.u32();
        if (!r.ok)
            break;
        catalog->m_byKey[app.key()] = catalog->m_apps.size();
        catalog->m_apps.push_back(std::move(app));
    }
    if (!r.ok)
        return nullptr;
    catalog->m_detailsPath = cacheDir + "/details.bin";
    return catalog;
}

const App* Catalog::find(const std::string& key) const
{
    const auto it = m_byKey.find(key);
    return it == m_byKey.end() ? nullptr : &m_apps[it->second];
}

const App* Catalog::find(Source source, const std::string& name) const
{
    return find((source == Source::Flathub ? "flathub/" : "deb/") + name);
}

std::optional<Details> Catalog::details(const App& app) const
{
    std::ifstream in(m_detailsPath, std::ios::binary);
    if (!in)
        return std::nullopt;
    std::string blob(app.detailsSize, '\0');
    in.seekg(std::streamoff(app.detailsOffset));
    in.read(blob.data(), std::streamsize(blob.size()));
    if (!in)
        return std::nullopt;
    Reader r {blob.data(), blob.data() + blob.size()};
    Details d;
    d.description = r.str();
    d.license = r.str();
    d.homepage = r.str();
    d.version = r.str();
    const uint32_t shots = r.u32();
    for (uint32_t i = 0; i < shots && r.ok; ++i) {
        Screenshot s;
        s.thumbnail = r.str();
        s.full = r.str();
        s.caption = r.str();
        d.screenshots.push_back(std::move(s));
    }
    const uint32_t kws = r.u32();
    for (uint32_t i = 0; i < kws && r.ok; ++i)
        d.keywords.push_back(r.str());
    if (!r.ok)
        return std::nullopt;
    return d;
}

std::vector<const App*> Catalog::search(std::string_view query, size_t limit,
                                       const std::function<int(const App&)>& boost) const
{
    std::vector<std::string> words;
    {
        std::string q = lowered(query);
        size_t i = 0;
        while (i < q.size()) {
            while (i < q.size() && q[i] == ' ')
                ++i;
            size_t j = i;
            while (j < q.size() && q[j] != ' ')
                ++j;
            if (j > i)
                words.push_back(q.substr(i, j - i));
            i = j;
        }
    }
    if (words.empty())
        return {};
    std::vector<std::pair<int, const App*>> hits;
    for (const App& app : m_apps) {
        const std::string& s = app.search;
        const size_t nameEnd = s.find('\n');
        const size_t idEnd = s.find('\n', nameEnd + 1);
        const size_t kwEnd = s.find('\n', idEnd + 1);
        int score = 0;
        bool all = true;
        for (const std::string& w : words) {
            const size_t at = s.find(w);
            if (at == std::string::npos) {
                all = false;
                break;
            }
            if (at == 0 && s.compare(0, nameEnd, w) == 0) score += 200;      // exact name
            else if (at == 0) score += 120;                                  // name prefix
            else if (at < nameEnd) score += (s[at - 1] == ' ' ? 90 : 60);   // in the name
            else if (at < idEnd) score += 40;                                // in the id
            else if (at < kwEnd) score += 35;                                // a keyword
            else score += 10;                                                // the summary
        }
        if (!all)
            continue;
        if (app.verified) score += 8;
        if (app.source == Source::Flathub) score += 3;
        if (boost) score += boost(app);
        hits.emplace_back(score, &app);
    }
    std::stable_sort(hits.begin(), hits.end(), [](const auto& a, const auto& b) {
        if (a.first != b.first)
            return a.first > b.first;
        return a.second->name < b.second->name;
    });
    std::vector<const App*> out;
    for (size_t i = 0; i < hits.size() && i < limit; ++i)
        out.push_back(hits[i].second);
    return out;
}

std::vector<const App*> Catalog::inCategory(uint32_t bit, const std::function<int(const App&)>& boost) const
{
    std::vector<std::pair<int, const App*>> scored;
    for (const App& app : m_apps)
        if (app.categories & bit)
            scored.emplace_back((boost ? boost(app) : 0) + (app.verified ? 6 : 0) + (app.source == Source::Flathub ? 2 : 0), &app);
    // The most popular first, then by name.
    std::stable_sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) {
        if (a.first != b.first)
            return a.first > b.first;
        return lowered(a.second->name) < lowered(b.second->name);
    });
    std::vector<const App*> out;
    out.reserve(scored.size());
    for (const auto& s : scored)
        out.push_back(s.second);
    return out;
}

} // namespace store
