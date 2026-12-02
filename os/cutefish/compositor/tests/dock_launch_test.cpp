// nexiloop: a second Dock click while an app is still starting does not start another copy.

#include <gtest/gtest.h>

#include "shell/dock/dock_model.h"

using cutefish::shell::DockItem;
using cutefish::shell::DockModel;

TEST(DockLaunch, SecondClickWhileStartingIsIgnored)
{
    const auto t0 = std::chrono::steady_clock::now();
    DockItem item;
    EXPECT_FALSE(DockModel::stillLaunching(item, t0));
    item.launchedAt = t0;
    EXPECT_TRUE(DockModel::stillLaunching(item, t0 + std::chrono::seconds(2)));
    EXPECT_FALSE(DockModel::stillLaunching(item, t0 + std::chrono::seconds(11)));
    item.windows.push_back(7);
    EXPECT_FALSE(DockModel::stillLaunching(item, t0 + std::chrono::seconds(2)));
}
