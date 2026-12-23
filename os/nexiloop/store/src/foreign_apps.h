#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace store {

struct ForeignApp
{
    std::string id, name, path, icon, status;
    bool canOpen = false;
};

std::vector<ForeignApp> foreignApps(std::string_view manifest, std::string_view query);

}
