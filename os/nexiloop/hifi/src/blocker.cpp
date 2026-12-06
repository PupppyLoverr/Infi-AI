#include "blocker.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <sstream>

#include "base/json.h"

namespace hifi {

using cutefish::base::json::Value;

const std::vector<std::string>& blockedHosts()
{
    // Advertising, analytics and tracking servers. Blocked when a page loads from them as a third
    // party, so visiting one of them on purpose still works.
    static const std::vector<std::string> hosts = {
        "doubleclick.net", "googlesyndication.com", "googleadservices.com", "google-analytics.com",
        "googletagmanager.com", "googletagservices.com", "adservice.google.com", "pagead2.googlesyndication.com",
        "imasdk.googleapis.com", "app-measurement.com", "connect.facebook.net", "an.facebook.com",
        "pixel.facebook.com", "analytics.twitter.com", "ads-twitter.com", "ads.linkedin.com", "px.ads.linkedin.com",
        "snap.licdn.com", "analytics.tiktok.com", "ads.tiktok.com", "bat.bing.com", "clarity.ms",
        "ads.yahoo.com", "analytics.yahoo.com", "sp.analytics.yahoo.com", "amazon-adsystem.com",
        "aax.amazon-adsystem.com", "adnxs.com", "adsrvr.org", "criteo.com", "criteo.net", "taboola.com",
        "outbrain.com", "rubiconproject.com", "pubmatic.com", "openx.net", "casalemedia.com", "indexww.com",
        "smartadserver.com", "teads.tv", "yieldmo.com", "sharethrough.com", "3lift.com", "triplelift.com",
        "media.net", "contextweb.com", "bidswitch.net", "adform.net", "adition.com", "smaato.net",
        "moatads.com", "doubleverify.com", "adsafeprotected.com", "scorecardresearch.com", "quantserve.com",
        "quantcount.com", "chartbeat.com", "chartbeat.net", "hotjar.com", "hotjar.io", "mouseflow.com",
        "fullstory.com", "crazyegg.com", "luckyorange.com", "inspectlet.com", "mixpanel.com", "segment.io",
        "segment.com", "cdn.segment.com", "api.segment.io", "amplitude.com", "heapanalytics.com", "kissmetrics.com",
        "optimizely.com", "newrelic.com", "nr-data.net", "bugsnag.com", "sentry-cdn.com", "branch.io",
        "app.link", "adjust.com", "appsflyer.com", "kochava.com", "onesignal.com", "pushwoosh.com",
        "zedo.com", "adroll.com", "perfectaudience.com", "rlcdn.com", "bluekai.com", "krxd.net", "exelator.com",
        "demdex.net", "omtrdc.net", "everesttech.net", "2o7.net", "tealiumiq.com", "tiqcdn.com", "ensighten.com",
        "parsely.com", "parse.ly", "comscore.com", "imrworldwide.com", "nielsen.com",
        "serving-sys.com", "flashtalking.com", "eyeota.net", "lotame.com", "crwdcntrl.net", "id5-sync.com",
        "liadm.com", "tapad.com", "agkn.com", "mathtag.com", "turn.com", "sitescout.com", "simpli.fi",
        "advertising.com", "adtechus.com", "yieldlab.net", "spotxchange.com", "spotx.tv", "springserve.com",
        "undertone.com", "gumgum.com", "33across.com", "sovrn.com", "lijit.com", "gemius.pl", "hit.gemius.pl",
        "mc.yandex.ru", "top-fwz1.mail.ru", "cnzz.com", "hm.baidu.com", "zemanta.com",
        "revcontent.com", "mgid.com", "propellerads.com", "popads.net", "popcash.net", "exoclick.com",
        "juicyads.com", "trafficjunky.net", "adcash.com", "hilltopads.net", "admaven.com", "onclickads.net",
        "statcounter.com", "histats.com", "clicky.com", "woopra.com", "matomo.cloud", "piwik.pro",
        "smartlook.com", "logrocket.io", "logrocket.com", "mouseflow.net", "contentsquare.net", "quantummetric.com",
        "glassboxdigital.io", "decibelinsight.net", "usabilla.com",
    };
    return hosts;
}

const std::vector<std::string>& hiddenSelectors()
{
    // Empty boxes left where an ad would have been.
    static const std::vector<std::string> s = {
        "ins.adsbygoogle", "[id^=\"div-gpt-ad\"]", "[id^=\"google_ads_iframe\"]", ".adsbygoogle",
        "[data-ad-slot]", "[data-google-query-id]", ".taboola", "[id^=\"taboola-\"]", ".OUTBRAIN",
        "[data-widget-id^=\"outbrain\"]", ".ad-slot", ".ad-banner", ".ad-container", ".advertisement",
    };
    return s;
}

static std::string trimmed(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r");
    if (a == std::string::npos)
        return {};
    return s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
}

static bool validHost(const std::string& h)
{
    if (h.empty() || h.size() > 253 || h.front() == '.' || h.back() == '.' || h.find("..") != std::string::npos)
        return false;
    return std::all_of(h.begin(), h.end(), [](unsigned char c) { return std::isalnum(c) || c == '.' || c == '-'; });
}

static std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

bool parseFilterLine(const std::string& raw, BlockRule* out)
{
    std::string line = trimmed(raw);
    if (line.empty() || line[0] == '!' || line[0] == '[')
        return false;
    BlockRule r;
    if (const size_t hide = line.find("##"); hide != std::string::npos) {
        r.kind = BlockRule::HideElements;
        r.onSite = lower(trimmed(line.substr(0, hide)));
        r.selector = trimmed(line.substr(hide + 2));
        if (r.selector.empty() || (!r.onSite.empty() && !validHost(r.onSite)) ||
            r.selector.find_first_of("{}") != std::string::npos)
            return false;
        *out = r;
        return true;
    }
    bool allow = false;
    if (line.rfind("@@", 0) == 0) {
        allow = true;
        line = line.substr(2);
    }
    std::string options;
    if (const size_t dollar = line.find('$'); dollar != std::string::npos) {
        options = line.substr(dollar + 1);
        line = line.substr(0, dollar);
    }
    if (line.rfind("||", 0) == 0)
        line = line.substr(2);
    if (!line.empty() && line.back() == '^')
        line.pop_back();
    line = lower(line);
    if (!validHost(line))
        return false;
    r.kind = allow ? BlockRule::AllowHost : BlockRule::BlockHost;
    r.host = line;
    r.thirdPartyOnly = options.find("third-party") != std::string::npos && options.find("~third-party") == std::string::npos;
    *out = r;
    return true;
}

std::vector<BlockRule> parseFilterList(const std::string& text)
{
    std::vector<BlockRule> rules;
    std::stringstream ss(text);
    std::string line;
    while (std::getline(ss, line)) {
        BlockRule r;
        if (parseFilterLine(line, &r))
            rules.push_back(r);
    }
    return rules;
}

std::string hostPattern(const std::string& host)
{
    std::string escaped;
    for (char c : host) {
        if (c == '.')
            escaped += "\\.";
        else
            escaped += c;
    }
    return "^[a-z]+://([^/:]+\\.)?" + escaped + "[:/]";
}

std::vector<std::string> splitSites(const std::string& allow)
{
    std::vector<std::string> out;
    std::stringstream ss(allow);
    std::string s;
    while (ss >> s) {
        s = lower(s);
        if (const size_t scheme = s.find("://"); scheme != std::string::npos)
            s = s.substr(scheme + 3);
        s = s.substr(0, s.find_first_of("/:"));
        if (validHost(s) && std::find(out.begin(), out.end(), s) == out.end())
            out.push_back(s);
    }
    return out;
}

static Value block(const std::string& host, bool thirdParty)
{
    Value trigger = Value::object();
    trigger.insert("url-filter", hostPattern(host));
    if (thirdParty)
        trigger.insert("load-type", Value(Value::Array {Value("third-party")}));
    Value action = Value::object();
    action.insert("type", "block");
    Value rule = Value::object();
    rule.insert("trigger", trigger);
    rule.insert("action", action);
    return rule;
}

static Value hide(const std::string& selector, const std::string& site)
{
    Value trigger = Value::object();
    trigger.insert("url-filter", ".*");
    if (!site.empty())
        trigger.insert("if-domain", Value(Value::Array {Value("*" + site)}));
    Value action = Value::object();
    action.insert("type", "css-display-none");
    action.insert("selector", selector);
    Value rule = Value::object();
    rule.insert("trigger", trigger);
    rule.insert("action", action);
    return rule;
}

static Value ignoreOn(const Value& domains, bool asRequest)
{
    Value trigger = Value::object();
    if (asRequest) {
        trigger.insert("url-filter", domains.toString());
    } else {
        trigger.insert("url-filter", ".*");
        trigger.insert("if-domain", domains);
    }
    Value action = Value::object();
    action.insert("type", "ignore-previous-rules");
    Value rule = Value::object();
    rule.insert("trigger", trigger);
    rule.insert("action", action);
    return rule;
}

std::string contentRules(const std::vector<BlockRule>& extra, const std::vector<std::string>& allowedSites)
{
    Value rules = Value(Value::Array {});
    for (const std::string& host : blockedHosts())
        if (validHost(host))
            rules.append(block(host, true));
    std::string generic;
    for (const std::string& s : hiddenSelectors())
        generic += (generic.empty() ? "" : ", ") + s;
    rules.append(hide(generic, {}));
    for (const BlockRule& r : extra) {
        if (r.kind == BlockRule::BlockHost)
            rules.append(block(r.host, r.thirdPartyOnly));
        else if (r.kind == BlockRule::HideElements)
            rules.append(hide(r.selector, r.onSite));
    }
    // Exceptions come last: they undo what came before.
    for (const BlockRule& r : extra)
        if (r.kind == BlockRule::AllowHost)
            rules.append(ignoreOn(Value(hostPattern(r.host)), true));
    if (!allowedSites.empty()) {
        Value domains = Value(Value::Array {});
        for (const std::string& s : allowedSites)
            domains.append("*" + s);
        rules.append(ignoreOn(domains, false));
    }
    return rules.serialize(true);
}

std::string rulesIdentifier(const std::string& json)
{
    // FNV-1a, 64 bits.
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : json) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    char out[32];
    std::snprintf(out, sizeof out, "hifi-%016llx", (unsigned long long)h);
    return out;
}

} // namespace hifi
