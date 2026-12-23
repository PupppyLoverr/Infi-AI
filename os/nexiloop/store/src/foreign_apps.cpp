#include "foreign_apps.h"

#include "base/json.h"

#include <algorithm>
#include <cctype>

namespace store {

static std::string lower(std::string_view input)
{
    std::string result(input);
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) { return std::tolower(c); });
    return result;
}

std::vector<ForeignApp> foreignApps(std::string_view manifest, std::string_view query)
{
    const auto json = cutefish::base::json::Value::parse(std::string(manifest));
    if (!json || !json->isArray())
        return {};
    std::vector<ForeignApp> result;
    const std::string needle = lower(query);
    for (const auto& row : json->toArray()) {
        if (!row.isObject())
            continue;
        ForeignApp app{row["id"].toString(), row["name"].toString(), row["path"].toString(), row["icon"].toString(), {}, false};
        if (app.id.empty() || app.name.empty() || lower(app.name).find(needle) == std::string::npos)
            continue;
        const auto& status = row["outcome"];
        const auto kind = status["outcome"].toString();
        app.canOpen = kind == "runs" && !app.path.empty();
        if (app.canOpen)
            app.status = "Ready to open";
        else if (kind == "linux-build")
            app.status = "Linux version available: " + status["name"].toString();
        else if (kind == "unsupported")
            app.status = "Can’t run here: " + status["reason"].toString();
        else
            app.status = "Not available";
        result.push_back(std::move(app));
    }
    return result;
}

}
