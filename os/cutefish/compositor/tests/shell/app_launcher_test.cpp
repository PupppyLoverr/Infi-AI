// nexiloop: the launcher starts an application once, even when the runtime answers late.

#include <chrono>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "base/desktop_entry.h"
#include "loop_test_util.h"
#include "shell/common/app_launcher.h"

using namespace cutefish;
namespace dbus = base::dbus;
using namespace std::chrono_literals;

namespace {

// A runtime that takes the start and answers only when told to (or never).
class SlowAppRuntime
{
public:
    explicit SlowAppRuntime(dbus::Connection *bus)
        : bus(bus)
        , object(bus, "/AppRuntime", "org.cutefish.AppRuntime")
    {
        object.addMethod("launchApplication", "sass", "u", [this](dbus::MethodCall &call) {
            ++applicationCalls;
            pending.push_back(call);
        });
        object.addMethod("launchCommand", "sasss", "u", [this](dbus::MethodCall &call) {
            ++commandCalls;
            pending.push_back(call);
        });
        EXPECT_TRUE(object.publish());
        EXPECT_TRUE(bus->requestName("org.cutefish.AppRuntime"));
    }
    ~SlowAppRuntime() { bus->releaseName("org.cutefish.AppRuntime"); }

    dbus::Connection *bus;
    dbus::Object object;
    std::vector<dbus::MethodCall> pending;
    int applicationCalls = 0;
    int commandCalls = 0;
};

base::DesktopEntry terminalEntry()
{
    base::DesktopEntry entry;
    entry.id = "nexiloop-terminal";
    entry.exec = "/bin/true";
    return entry;
}

} // namespace

// The first start after boot: the runtime is busy and answers after the
// launcher's timeout. It is not asked again, and nothing is started here.
TEST(AppLauncherTest, ALateRuntimeIsNotAskedTwice)
{
    dbus::Connection *bus = dbus::Connection::session(core::mainLoop());
    ASSERT_NE(bus, nullptr);
    SlowAppRuntime runtime(bus);
    shell::ApplicationLauncher launcher(bus);
    launcher.setRuntimeTimeout(300ms);
    std::optional<bool> started;
    launcher.launch(terminalEntry(), {}, [&](bool ok) { started = ok; });
    ASSERT_TRUE(test::runUntil([&] { return started.has_value(); }));
    EXPECT_TRUE(*started);
    test::runFor(800ms);
    EXPECT_EQ(runtime.applicationCalls, 1);
    EXPECT_EQ(runtime.commandCalls, 0);
}

TEST(AppLauncherTest, OnlyARefusalOrAMissingRuntimeFallsBack)
{
    using shell::ApplicationLauncher;
    EXPECT_FALSE(ApplicationLauncher::runtimeMissed(dbus::Reply({}, dbus::Error {"org.freedesktop.DBus.Error.NoReply", "timed out"})));
    EXPECT_FALSE(ApplicationLauncher::runtimeMissed(dbus::Reply({}, dbus::Error {"org.freedesktop.DBus.Error.Timeout", "timed out"})));
    EXPECT_TRUE(ApplicationLauncher::runtimeMissed(dbus::Reply({}, dbus::Error {"org.freedesktop.DBus.Error.ServiceUnknown", "none"})));
    EXPECT_TRUE(ApplicationLauncher::runtimeMissed(dbus::Reply({}, dbus::Error {"org.freedesktop.DBus.Error.NameHasNoOwner", "none"})));
    EXPECT_TRUE(ApplicationLauncher::runtimeMissed(dbus::Reply({}, dbus::Error {"org.freedesktop.DBus.Error.UnknownMethod", "old"})));
}
